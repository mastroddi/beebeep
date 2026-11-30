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

#include "RelayRoutingTable.h"

#include <algorithm>

RelayRoutingTable::RelayRoutingTable() = default;

void RelayRoutingTable::addCandidate( const QUuid& user_uuid, VNumber hop_user_id )
{
  Candidate* candidate = findCandidate( user_uuid, hop_user_id );
  if( candidate == nullptr )
  {
    Candidate fresh;
    fresh.hopUserId = hop_user_id;
    m_candidates[ user_uuid ].append( fresh );
    candidate = &m_candidates[ user_uuid ].last();
  }

  candidate->announcedOrder = ++m_order;
  candidate->consecutiveFailures = 0;
}

QList<VNumber> RelayRoutingTable::candidatesFor( const QUuid& user_uuid, const std::function<bool( VNumber )>& is_contacts_only_hop ) const
{
  QList<Candidate> ranked = m_candidates.value( user_uuid );
  std::stable_sort( ranked.begin(), ranked.end(), [ &is_contacts_only_hop ]( const Candidate& a, const Candidate& b )
  {
    if( a.consecutiveFailures != b.consecutiveFailures )
      return a.consecutiveFailures < b.consecutiveFailures;
    if( a.lastSuccessOrder != b.lastSuccessOrder )
      return a.lastSuccessOrder > b.lastSuccessOrder;
    if( is_contacts_only_hop )
    {
      const bool a_restricted = is_contacts_only_hop( a.hopUserId );
      const bool b_restricted = is_contacts_only_hop( b.hopUserId );
      if( a_restricted != b_restricted )
        return b_restricted;
    }
    return a.announcedOrder > b.announcedOrder;
  } );

  QList<VNumber> hops;
  hops.reserve( ranked.size() );
  for( const Candidate& candidate : ranked )
    hops.append( candidate.hopUserId );
  return hops;
}

RelayRoutingTable::Recharges RelayRoutingTable::removeCandidate( const QUuid& user_uuid, VNumber hop_user_id )
{
  Recharges recharges;
  const auto it = m_candidates.find( user_uuid );
  if( it == m_candidates.end() )
    return recharges;

  it.value().removeIf( [ hop_user_id ]( const Candidate& candidate ) { return candidate.hopUserId == hop_user_id; } );
  if( it.value().isEmpty() )
    m_candidates.erase( it );
  afterCandidateRemoved( user_uuid, hop_user_id, recharges );
  return recharges;
}

QList<QUuid> RelayRoutingTable::usersReachableVia( VNumber hop_user_id ) const
{
  QList<QUuid> user_uuids;
  for( auto it = m_candidates.constBegin(); it != m_candidates.constEnd(); ++it )
  {
    for( const Candidate& candidate : it.value() )
    {
      if( candidate.hopUserId != hop_user_id )
        continue;

      user_uuids.append( it.key() );
      break;
    }
  }
  return user_uuids;
}

RelayRoutingTable::Recharges RelayRoutingTable::removeCandidatesVia( VNumber hop_user_id )
{
  Recharges recharges;
  for( const QUuid& user_uuid : usersReachableVia( hop_user_id ) )
  {
    const auto it = m_candidates.find( user_uuid );
    it.value().removeIf( [ hop_user_id ]( const Candidate& candidate ) { return candidate.hopUserId == hop_user_id; } );
    if( it.value().isEmpty() )
      m_candidates.erase( it );
    afterCandidateRemoved( user_uuid, hop_user_id, recharges );
  }
  return recharges;
}

void RelayRoutingTable::afterCandidateRemoved( const QUuid& user_uuid, VNumber hop_user_id, Recharges& recharges )
{
  if( !m_hints.contains( user_uuid ) )
    return;

  const auto it = m_candidates.constFind( user_uuid );
  if( it == m_candidates.constEnd() )
  {
    m_hints.forget( user_uuid );
    m_lastAddresses.remove( user_uuid );
    return;
  }

  if( m_hints.chargedTo( user_uuid ) != hop_user_id )
    return;
  const VNumber remaining_hop = it.value().constFirst().hopUserId;
  m_hints.chargeTo( user_uuid, remaining_hop );
  recharges[ remaining_hop ].append( user_uuid );
}

void RelayRoutingTable::forgetUser( const QUuid& user_uuid )
{
  m_candidates.remove( user_uuid );
  m_lastAddresses.remove( user_uuid );
  m_hints.forget( user_uuid );
}

QList<QUuid> RelayRoutingTable::routedUsers() const
{
  return m_candidates.keys();
}

bool RelayRoutingTable::hasCandidates( const QUuid& user_uuid ) const
{
  return !m_candidates.value( user_uuid ).isEmpty();
}

void RelayRoutingTable::recordDeliverySucceeded( const QUuid& user_uuid, VNumber hop_user_id )
{
  Candidate* candidate = findCandidate( user_uuid, hop_user_id );
  if( candidate == nullptr )
    return;

  candidate->lastSuccessOrder = ++m_order;
  candidate->consecutiveFailures = 0;
}

void RelayRoutingTable::recordDeliveryFailed( const QUuid& user_uuid, VNumber hop_user_id )
{
  Candidate* candidate = findCandidate( user_uuid, hop_user_id );
  if( candidate != nullptr )
    ++candidate->consecutiveFailures;
}

void RelayRoutingTable::noteLastAddress( const QUuid& user_uuid, const NetworkAddress& address )
{
  m_lastAddresses.insert( user_uuid, address );
}

NetworkAddress RelayRoutingTable::lastAddress( const QUuid& user_uuid ) const
{
  return m_lastAddresses.value( user_uuid );
}

const GossipHintTable& RelayRoutingTable::hints() const noexcept
{
  return m_hints;
}

GossipHintTable::KeyReport RelayRoutingTable::noteHint( const QUuid& user_uuid, VNumber reporter_id, const QByteArray& e2e_key )
{
  return m_hints.note( user_uuid, reporter_id, e2e_key );
}

void RelayRoutingTable::disownHintKey( const QUuid& user_uuid )
{
  m_hints.disownKey( user_uuid );
}

QByteArray RelayRoutingTable::takeHintKey( const QUuid& user_uuid )
{
  QByteArray key = m_hints.key( user_uuid );
  m_hints.forget( user_uuid );
  return key;
}

int RelayRoutingTable::evictHintsOver( int max_hints )
{
  const QList<QUuid> evicted = m_hints.evictOver( max_hints );
  for( const QUuid& user_uuid : evicted )
  {
    m_candidates.remove( user_uuid );
    m_lastAddresses.remove( user_uuid );
  }
  return static_cast<int>( evicted.size() );
}

RelayRoutingTable::Candidate* RelayRoutingTable::findCandidate( const QUuid& user_uuid, VNumber hop_user_id )
{
  const auto it = m_candidates.find( user_uuid );
  if( it == m_candidates.end() )
    return nullptr;

  for( Candidate& candidate : it.value() )
  {
    if( candidate.hopUserId == hop_user_id )
      return &candidate;
  }
  return nullptr;
}
