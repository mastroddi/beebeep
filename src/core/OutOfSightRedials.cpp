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


#include "OutOfSightRedials.h"

#include <algorithm>

void OutOfSightRedials::setMax( int max_entries )
{
  m_max = std::max( 0, max_entries );
  while( m_entries.size() > m_max )
    m_entries.removeFirst();
}

void OutOfSightRedials::note( const Entry& entry )
{
  forget( entry.uuid, entry.e2eKey );
  if( m_max <= 0 )
    return;
  if( m_entries.size() >= m_max )
    m_entries.removeFirst();
  m_entries.append( entry );
}

void OutOfSightRedials::forget( const QUuid& uuid )
{
  m_entries.removeIf( [ &uuid ]( const Entry& entry ) { return entry.uuid == uuid; } );
}

void OutOfSightRedials::forget( const QUuid& uuid, const QByteArray& e2e_key )
{
  m_entries.removeIf( [ &uuid, &e2e_key ]( const Entry& entry ) { return entry.uuid == uuid && entry.e2eKey == e2e_key; } );
}

int OutOfSightRedials::forgetNetworksNotIn( const QSet<QString>& network_keys )
{
  return static_cast<int>( m_entries.removeIf( [ &network_keys ]( const Entry& entry ) { return !network_keys.contains( entry.networkKey ); } ) );
}

QList<OutOfSightRedials::Entry> OutOfSightRedials::takeInSight( const std::function<bool( const Entry& )>& in_sight )
{
  QList<Entry> taken;
  m_entries.removeIf( [ &in_sight, &taken ]( const Entry& entry )
  {
    if( !in_sight( entry ) )
      return false;
    taken.append( entry );
    return true;
  } );
  return taken;
}

std::optional<OutOfSightRedials::Entry> OutOfSightRedials::take( const QUuid& uuid, const QByteArray& e2e_key )
{
  const auto found = std::ranges::find_if( m_entries, [ &uuid, &e2e_key ]( const Entry& entry ) { return entry.uuid == uuid && entry.e2eKey == e2e_key; } );
  if( found == m_entries.end() )
    return std::nullopt;
  Entry entry = *found;
  m_entries.erase( found );
  return entry;
}

void OutOfSightRedials::clear()
{
  m_entries.clear();
}

QList<QUuid> OutOfSightRedials::uuids() const
{
  QList<QUuid> uuids;
  uuids.reserve( m_entries.size() );
  for( const Entry& entry : m_entries )
    uuids.append( entry.uuid );
  return uuids;
}
