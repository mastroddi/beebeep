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



#include "DiscoveryPeerMemory.h"

#include <algorithm>

bool DiscoveryPeerMemory::isKnown( const QByteArray& id ) const
{
  return m_entries.contains( id );
}

bool DiscoveryPeerMemory::isStale( const QByteArray& id, quint64 counter ) const
{
  const auto it = m_entries.constFind( id );
  return it != m_entries.cend() && counter <= it->lastCounter;
}

DiscoveryPeerMemory::Heard DiscoveryPeerMemory::noteAnnounce( const QByteArray& id, quint64 counter, int interface_index, quint32 validity_secs,
                                                            qint64 now_msecs, int min_validity_secs, int max_validity_secs )
{
  // Our bounds, never the sender's; a minimum above the maximum gives the maximum (AnnounceConfigStore warns about it).
  const qint64 clamped_secs = std::min<qint64>( std::max<qint64>( validity_secs, min_validity_secs ), max_validity_secs );

  auto it = m_entries.find( id );
  Heard heard = Heard::Renewal;
  if( it == m_entries.end() )
  {
    heard = Heard::NewId;
    it = m_entries.insert( id, Entry() );
  }
  else if( it->withdrawn )
  {
    // Back after a Bye (a resume) is a new start as far as it is concerned: it may need our answer.
    heard = Heard::NewStart;
  }

  it->lastCounter = counter;
  it->interfaceIndex = interface_index;
  it->expiresAtMsecs = now_msecs + clamped_secs * 1000;
  it->withdrawn = false;
  return heard;
}

bool DiscoveryPeerMemory::noteSight( const QByteArray& id, const QList<QByteArray>& circle_tokens, bool relay, bool in_sight )
{
  const auto it = m_entries.find( id );
  if( it == m_entries.end() )
    return false;
  const bool came_into_sight = it->outOfSight && in_sight;
  it->outOfSight = !in_sight;
  it->circleTokens = circle_tokens;
  it->relay = relay;
  return came_into_sight;
}

void DiscoveryPeerMemory::judgeSightAgain( const CircleSight::Facts& local, const std::function<bool( int )>& circles_count_on )
{
  for( auto it = m_entries.begin(); it != m_entries.end(); ++it )
  {
    if( circles_count_on && !circles_count_on( it->interfaceIndex ) )
      continue;
    if( !CircleSight::inSight( local, CircleSight::heard( local.circles, it->circleTokens, it.key(), it->relay ) ) )
      it->outOfSight = true;
  }
}

bool DiscoveryPeerMemory::noteBye( const QByteArray& id, quint64 counter )
{
  const auto it = m_entries.find( id );
  if( it == m_entries.end() )
    return false;
  it->lastCounter = std::max( it->lastCounter, counter );
  it->withdrawn = true;
  return true;
}

int DiscoveryPeerMemory::heardPeers( qint64 now_msecs ) const
{
  QHash<int, int> per_interface;
  int largest = 0;
  for( const Entry& entry : m_entries )
  {
    if( entry.withdrawn || entry.expiresAtMsecs <= now_msecs )
      continue;
    largest = std::max( largest, ++per_interface[ entry.interfaceIndex ] );
  }
  return largest;
}

void DiscoveryPeerMemory::prune( qint64 now_msecs )
{
  m_entries.removeIf( [ now_msecs ]( const auto& item ) { return item.value().expiresAtMsecs <= now_msecs; } );
}

void DiscoveryPeerMemory::clear() noexcept
{
  m_entries.clear();
}

int DiscoveryPeerMemory::size() const noexcept
{
  return static_cast<int>( m_entries.size() );
}
