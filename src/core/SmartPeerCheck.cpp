//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#include "SmartPeerCheck.h"

#include <algorithm>

SmartPeerCheck::SmartPeerCheck( const KeepaliveConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below )
  : m_config( config )
  , m_monotonicMsecs( std::move( monotonic_msecs ) )
  , m_randomBelow( std::move( random_below ) )
{
}

void SmartPeerCheck::setConfig( const KeepaliveConfig& config )
{
  m_config = config;
}

QList<SmartPeerCheck::Target> SmartPeerCheck::suspected( VNumber suspect_id, const QList<GroupFacts>& groups )
{
  if( m_config.hintMaxRecipients <= 0 || m_toldAbout.contains( suspect_id ) )
    return {};

  // One message per member: the first group that names it names it.
  QList<Target> candidates;
  QSet<VNumber> seen;
  for( const GroupFacts& group : groups )
  {
    for( VNumber member_id : group.reachableMembers )
    {
      if( member_id == suspect_id || member_id == ID_LOCAL_USER || seen.contains( member_id ) )
        continue;
      seen.insert( member_id );
      candidates.append( Target{ member_id, group.groupId, group.groupUuid } );
    }
  }
  if( candidates.isEmpty() )
    return {};

  // At random, so the same members are not everybody's messengers.
  QList<Target> chosen;
  while( chosen.size() < m_config.hintMaxRecipients && !candidates.isEmpty() )
  {
    const qsizetype picked = static_cast<qsizetype>( m_randomBelow( static_cast<quint32>( candidates.size() ) ) );
    chosen.append( candidates.takeAt( picked ) );
  }
  m_toldAbout.insert( suspect_id );
  return chosen;
}

void SmartPeerCheck::peerRecovered( VNumber suspect_id )
{
  m_toldAbout.remove( suspect_id );
}

bool SmartPeerCheck::wasToldAbout( VNumber suspect_id ) const noexcept
{
  return m_toldAbout.contains( suspect_id );
}

SmartPeerCheck::Decision SmartPeerCheck::onRequest( VNumber sender_id, VNumber suspect_id, const RequestFacts& facts )
{
  using PeerCheckProtocol::IgnoreReason;
  prune();

  Decision decision;
  const auto ignore = [ &decision ]( IgnoreReason reason )
  {
    decision.reason = reason;
    return decision;
  };

  if( !facts.isDecodable )
    return ignore( IgnoreReason::Undecodable );
  if( !facts.isKnownPeer )
    return ignore( IgnoreReason::UnknownPeer );
  if( !facts.isMember )
    return ignore( IgnoreReason::NotMember );
  if( !facts.isDirect )
    return ignore( IgnoreReason::NotDirect );
  if( facts.isAlreadyKnown )
    return ignore( IgnoreReason::AlreadyKnown );
  if( m_lastActedBySender.contains( sender_id ) )
    return ignore( IgnoreReason::RateLimited );
  if( m_dueBySuspect.contains( suspect_id ) )
    return ignore( IgnoreReason::Coalesced );
  if( m_dueBySuspect.size() >= m_config.hintMaxPending )
    return ignore( IgnoreReason::PendingFull );

  const qint64 now = m_monotonicMsecs();
  decision.isScheduled = true;
  decision.dueInMsecs = static_cast<qint64>( m_randomBelow( static_cast<quint32>( std::max( 1, m_config.hintJitterMsecs ) ) ) );
  m_dueBySuspect.insert( suspect_id, now + decision.dueInMsecs );
  m_lastActedBySender.insert( sender_id, now );
  return decision;
}

QList<VNumber> SmartPeerCheck::takeDue()
{
  prune();
  const qint64 now = m_monotonicMsecs();
  QList<VNumber> due;
  for( auto it = m_dueBySuspect.begin(); it != m_dueBySuspect.end(); )
  {
    if( it.value() <= now )
    {
      due.append( it.key() );
      it = m_dueBySuspect.erase( it );
    }
    else
    {
      ++it;
    }
  }
  return due;
}

qint64 SmartPeerCheck::msecsUntilNextDue() const
{
  if( m_dueBySuspect.isEmpty() )
    return -1;
  const qint64 earliest = *std::ranges::min_element( m_dueBySuspect );
  return std::max<qint64>( 0, earliest - m_monotonicMsecs() );
}

int SmartPeerCheck::pendingCount() const noexcept
{
  return static_cast<int>( m_dueBySuspect.size() );
}

int SmartPeerCheck::rememberedSenderCount() const noexcept
{
  return static_cast<int>( m_lastActedBySender.size() );
}

void SmartPeerCheck::prune()
{
  const qint64 now = m_monotonicMsecs();
  const qint64 interval = m_config.hintSenderIntervalMsecs;
  m_lastActedBySender.removeIf( [ now, interval ]( const QHash<VNumber, qint64>::iterator& it ) { return now - it.value() >= interval; } );
}

void SmartPeerCheck::reset()
{
  m_toldAbout.clear();
  m_lastActedBySender.clear();
  m_dueBySuspect.clear();
}
