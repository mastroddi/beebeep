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

#include "GossipHintTable.h"
#include "X25519Utils.h"

#include <algorithm>
#include <utility>

GossipHintTable::GossipHintTable() = default;

GossipHintTable::KeyReport GossipHintTable::note( const QUuid& uuid, VNumber reporter_id, const QByteArray& e2e_key )
{
  auto it = m_hints.find( uuid );
  if( it == m_hints.end() )
  {
    Hint fresh;
    fresh.reporterId = reporter_id;
    it = m_hints.insert( uuid, fresh );
  }
  it->announcedOrder = ++m_order;

  if( !X25519Utils::isPublicKeySized( e2e_key ) )
    return KeyReport::None; // none reported, or one that cannot be a key: never stored
  if( e2e_key == it->e2eKey )
  {
    if( it->keyReporterId != ID_INVALID )
      return KeyReport::None;
    // Disowned: the key that stands, reported again, is its new reporter's to pay for.
    it->keyReporterId = reporter_id;
    it->reporterId = reporter_id;
    return KeyReport::Stored;
  }
  if( !it->e2eKey.isEmpty() )
    return KeyReport::Disagrees;
  it->e2eKey = e2e_key;
  it->reporterId = reporter_id; // whoever chose the key pays for what it opens
  it->keyReporterId = reporter_id;
  return KeyReport::Stored;
}

bool GossipHintTable::contains( const QUuid& uuid ) const
{
  return m_hints.contains( uuid );
}

QByteArray GossipHintTable::key( const QUuid& uuid ) const
{
  return m_hints.value( uuid ).e2eKey;
}

VNumber GossipHintTable::chargedTo( const QUuid& uuid ) const
{
  return m_hints.value( uuid ).reporterId;
}

void GossipHintTable::chargeTo( const QUuid& uuid, VNumber reporter_id )
{
  const auto it = m_hints.find( uuid );
  if( it != m_hints.end() )
    it->reporterId = reporter_id;
}

VNumber GossipHintTable::keyReportedBy( const QUuid& uuid ) const
{
  return m_hints.value( uuid ).keyReporterId;
}

void GossipHintTable::disownKey( const QUuid& uuid )
{
  const auto it = m_hints.find( uuid );
  if( it != m_hints.end() )
    it->keyReporterId = ID_INVALID;
}

void GossipHintTable::forget( const QUuid& uuid )
{
  m_hints.remove( uuid );
}

int GossipHintTable::size() const noexcept
{
  return static_cast<int>( m_hints.size() );
}

QList<QUuid> GossipHintTable::evictOver( int max_hints )
{
  QList<QUuid> evicted;
  qsizetype remaining = m_hints.size();
  if( remaining <= max_hints )
    return evicted;

  // Newest first in each list, so the oldest comes off the end.
  QHash<VNumber, QList<std::pair<quint64, QUuid>>> by_reporter;
  for( auto it = m_hints.constBegin(); it != m_hints.constEnd(); ++it )
    by_reporter[ it->reporterId ].append( { it->announcedOrder, it.key() } );
  for( QList<std::pair<quint64, QUuid>>& hints : by_reporter )
    std::ranges::sort( hints, std::greater<>{}, []( const std::pair<quint64, QUuid>& hint ) { return hint.first; } );

  while( remaining > max_hints )
  {
    auto holding_most = by_reporter.begin();
    for( auto it = by_reporter.begin(); it != by_reporter.end(); ++it )
    {
      if( it->size() > holding_most->size() )
        holding_most = it;
    }

    const QUuid oldest = holding_most->takeLast().second;
    m_hints.remove( oldest );
    evicted.append( oldest );
    --remaining;
  }
  return evicted;
}
