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



#include "CompactPacketStore.h"

#include <QHash>

#include <algorithm>

void CompactPacketStore::setLimits( qsizetype capacity_bytes, int link_percent ) noexcept
{
  m_capacityBytes = std::max<qsizetype>( capacity_bytes, 0 );
  m_linkPercent = std::clamp( link_percent, 1, 100 );
}

bool CompactPacketStore::add( const Entry& entry )
{
  const qsizetype size = entry.frame.size();
  if( size > m_capacityBytes )
    return false;

  const qsizetype link_share = std::max( size, m_capacityBytes * m_linkPercent / 100 );
  while( bytesFrom( entry.ingressLink ) + size > link_share )
    erase( std::ranges::find_if( m_entries, [ &entry ]( const Entry& kept ) { return kept.ingressLink == entry.ingressLink; } ) );
  while( m_bytes + size > m_capacityBytes )
  {
    // the largest holder, in bytes, loses its oldest; on a tie, the one holding the oldest frame
    QHash<int, qsizetype> held;
    for( const Entry& kept : std::as_const( m_entries ) )
      held[ kept.ingressLink ] += kept.frame.size();
    const qsizetype most = *std::ranges::max_element( held );
    erase( std::ranges::find_if( m_entries, [ &held, most ]( const Entry& kept ) { return held.value( kept.ingressLink ) == most; } ) );
  }
  m_entries.append( entry );
  m_bytes += size;
  return true;
}

void CompactPacketStore::expire( qint64 now_msecs )
{
  for( auto it = m_entries.begin(); it != m_entries.end(); )
    it = now_msecs >= it->expiresAtMsecs ? erase( it ) : std::next( it );
}

void CompactPacketStore::expireKeptBefore( qint64 cutoff_msecs )
{
  while( !m_entries.isEmpty() && m_entries.constFirst().atMsecs <= cutoff_msecs )
    erase( m_entries.begin() );
}

bool CompactPacketStore::remove( const QByteArray& key )
{
  const auto it = std::ranges::find_if( m_entries, [ &key ]( const Entry& kept ) { return kept.key == key; } );
  if( it == m_entries.end() )
    return false;
  erase( it );
  return true;
}

bool CompactPacketStore::contains( const QByteArray& key ) const
{
  return find( key ) != nullptr;
}

const CompactPacketStore::Entry* CompactPacketStore::find( const QByteArray& key ) const
{
  const auto it = std::ranges::find_if( m_entries, [ &key ]( const Entry& kept ) { return kept.key == key; } );
  return it == m_entries.cend() ? nullptr : &*it;
}

QList<CompactPacketStore::Entry>::iterator CompactPacketStore::erase( QList<Entry>::iterator entry )
{
  m_bytes -= entry->frame.size();
  return m_entries.erase( entry );
}

qsizetype CompactPacketStore::bytesFrom( int link ) const noexcept
{
  qsizetype bytes = 0;
  for( const Entry& kept : m_entries )
    bytes += kept.ingressLink == link ? kept.frame.size() : 0;
  return bytes;
}
