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

bool DiscoveryPeerMemory::isKnown( const QUuid& uuid, const QByteArray& signing_key ) const
{
  const auto uuid_it = m_entries.constFind( uuid );
  return uuid_it != m_entries.cend() && uuid_it->contains( signing_key );
}

bool DiscoveryPeerMemory::isStale( const QUuid& uuid, const QByteArray& signing_key, quint64 counter ) const
{
  const auto uuid_it = m_entries.constFind( uuid );
  if( uuid_it == m_entries.cend() )
    return false;
  const auto key_it = uuid_it->constFind( signing_key );
  return key_it != uuid_it->cend() && counter <= key_it->lastCounter;
}

DiscoveryPeerMemory::Heard DiscoveryPeerMemory::noteAnnounce( const QUuid& uuid, const QByteArray& signing_key, quint64 counter, int interface_index,
                                                            quint32 validity_secs, qint64 now_msecs, int min_validity_secs, int max_validity_secs )
{
  // Our bounds, never the sender's; a minimum above the maximum gives the maximum (AnnounceConfigStore warns about it).
  const qint64 clamped_secs = std::min<qint64>( std::max<qint64>( validity_secs, min_validity_secs ), max_validity_secs );

  QHash<QByteArray, Entry>& keys = m_entries[ uuid ];
  auto key_it = keys.find( signing_key );
  Heard heard = Heard::Renewal;
  if( key_it == keys.end() )
  {
    heard = Heard::NewPair;
    key_it = keys.insert( signing_key, Entry() );
    ++m_size;
  }
  else if( key_it->withdrawn || ( counter >> 32 ) != ( key_it->lastCounter >> 32 ) )
  {
    // Back after a Bye (a resume) is a new start as far as it is concerned: it may need our answer.
    heard = Heard::NewStart;
  }

  key_it->lastCounter = counter;
  key_it->interfaceIndex = interface_index;
  key_it->expiresAtMsecs = now_msecs + clamped_secs * 1000;
  key_it->withdrawn = false;
  return heard;
}

QList<QByteArray> DiscoveryPeerMemory::byeCandidateKeys( const QUuid& uuid, quint64 counter ) const
{
  QList<QByteArray> keys;
  const auto uuid_it = m_entries.constFind( uuid );
  if( uuid_it == m_entries.cend() )
    return keys;
  for( auto key_it = uuid_it->cbegin(); key_it != uuid_it->cend(); ++key_it )
  {
    if( counter > key_it->lastCounter )
      keys.append( key_it.key() );
  }
  return keys;
}

bool DiscoveryPeerMemory::noteSight( const QUuid& uuid, const QByteArray& signing_key, const CircleSight::Facts& declared, bool in_sight )
{
  const auto uuid_it = m_entries.find( uuid );
  if( uuid_it == m_entries.end() )
    return false;
  const auto key_it = uuid_it->find( signing_key );
  if( key_it == uuid_it->end() )
    return false;
  const bool came_into_sight = key_it->outOfSight && in_sight;
  key_it->outOfSight = !in_sight;
  key_it->declared = declared;
  return came_into_sight;
}

void DiscoveryPeerMemory::judgeSightAgain( const CircleSight::Facts& local, const std::function<bool( int )>& circles_count_on )
{
  for( QHash<QByteArray, Entry>& pairs : m_entries )
  {
    for( Entry& entry : pairs )
    {
      if( circles_count_on && !circles_count_on( entry.interfaceIndex ) )
        continue;
      if( !CircleSight::inSight( local, entry.declared ) )
        entry.outOfSight = true;
    }
  }
}

void DiscoveryPeerMemory::noteBye( const QUuid& uuid, const QByteArray& signing_key, quint64 counter )
{
  const auto uuid_it = m_entries.find( uuid );
  if( uuid_it == m_entries.end() )
    return;
  const auto key_it = uuid_it->find( signing_key );
  if( key_it == uuid_it->end() )
    return;
  key_it->lastCounter = std::max( key_it->lastCounter, counter );
  key_it->withdrawn = true;
}

int DiscoveryPeerMemory::heardPeers( qint64 now_msecs ) const
{
  QHash<int, int> per_interface;
  int largest = 0;
  for( const QHash<QByteArray, Entry>& keys : m_entries )
  {
    for( const Entry& entry : keys )
    {
      if( entry.withdrawn || entry.expiresAtMsecs <= now_msecs )
        continue;
      largest = std::max( largest, ++per_interface[ entry.interfaceIndex ] );
    }
  }
  return largest;
}

void DiscoveryPeerMemory::prune( qint64 now_msecs )
{
  for( auto uuid_it = m_entries.begin(); uuid_it != m_entries.end(); )
  {
    for( auto key_it = uuid_it->begin(); key_it != uuid_it->end(); )
    {
      if( key_it->expiresAtMsecs <= now_msecs )
      {
        key_it = uuid_it->erase( key_it );
        --m_size;
      }
      else
      {
        ++key_it;
      }
    }
    uuid_it = uuid_it->isEmpty() ? m_entries.erase( uuid_it ) : std::next( uuid_it );
  }
}

void DiscoveryPeerMemory::clear() noexcept
{
  m_entries.clear();
  m_size = 0;
}

int DiscoveryPeerMemory::size() const noexcept
{
  return m_size;
}
