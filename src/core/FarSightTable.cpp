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


#include "FarSightTable.h"

#include <algorithm>

void FarSightTable::setMax( int max_entries )
{
  m_max = std::max( 0, max_entries );
  evictOver( m_max );
}

std::optional<bool> FarSightTable::note( const Entry& entry )
{
  if( m_max <= 0 || entry.subject.isNull() )
    return std::nullopt;
  std::optional<bool> previous;
  if( const auto it = m_entries.constFind( entry.subject ); it != m_entries.cend() )
    previous = it->first.inSight;
  m_entries.insert( entry.subject, { entry, ++m_stamp } );
  m_order.enqueue( { entry.subject, m_stamp } );
  evictOver( m_max );

  // Refreshed entries leave stale pairs behind: rebuilt when they outnumber the live ones.
  if( m_order.size() > 2 * std::max<qsizetype>( m_entries.size(), 1 ) )
  {
    QList<std::pair<QUuid, quint64>> live;
    live.reserve( m_entries.size() );
    for( auto it = m_entries.cbegin(); it != m_entries.cend(); ++it )
      live.append( { it.key(), it->second } );
    std::ranges::sort( live, {}, &std::pair<QUuid, quint64>::second );
    m_order.clear();
    for( const auto& pair : std::as_const( live ) )
      m_order.enqueue( pair );
  }
  return previous;
}

std::optional<bool> FarSightTable::verdict( const QUuid& subject ) const
{
  const auto it = m_entries.constFind( subject );
  if( it == m_entries.cend() )
    return std::nullopt;
  return it->first.inSight;
}

std::optional<FarSightTable::Entry> FarSightTable::entry( const QUuid& subject ) const
{
  const auto it = m_entries.constFind( subject );
  if( it == m_entries.cend() )
    return std::nullopt;
  return it->first;
}

void FarSightTable::forget( const QUuid& subject )
{
  m_entries.remove( subject ); // its pair in m_order is stale now
}

QList<QUuid> FarSightTable::rejudge( const std::function<bool( const Entry& )>& judge )
{
  QList<QUuid> changed;
  for( auto it = m_entries.begin(); it != m_entries.end(); ++it )
  {
    const bool in_sight = judge( it->first );
    if( in_sight != it->first.inSight )
    {
      it->first.inSight = in_sight;
      changed.append( it.key() );
    }
  }
  return changed;
}

void FarSightTable::clear()
{
  m_entries.clear();
  m_order.clear();
}

void FarSightTable::evictOver( int max_entries )
{
  while( m_entries.size() > max_entries && !m_order.isEmpty() )
  {
    const std::pair<QUuid, quint64> oldest = m_order.dequeue();
    const auto it = m_entries.constFind( oldest.first );
    if( it != m_entries.cend() && it->second == oldest.second )
      m_entries.remove( oldest.first );
  }
}
