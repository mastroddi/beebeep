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



#include "AnnounceBindingTable.h"

bool AnnounceBindingTable::bind( const QUuid& uuid, const QList<QByteArray>& ids, const QDateTime& profile_version, const QDateTime& avatar_version )
{
  if( uuid.isNull() )
    return false;
  Peer& peer = m_peers[ uuid ];
  const bool changed = peer.ids != ids;
  for( const QByteArray& id : std::as_const( peer.ids ) )
  {
    if( m_uuidOfId.value( id ) == uuid )
      m_uuidOfId.remove( id );
  }
  peer.ids = ids;
  peer.profileVersion = profile_version;
  peer.avatarVersion = avatar_version;
  peer.releaseAtMsecs = 0;
  // **The latest teller wins an id**: two peers never share a key, so a clash is only a stale entry.
  for( const QByteArray& id : ids )
    m_uuidOfId.insert( id, uuid );
  return changed;
}

void AnnounceBindingTable::release( const QUuid& uuid, qint64 until_msecs )
{
  const auto it = m_peers.find( uuid );
  if( it != m_peers.end() )
    it->releaseAtMsecs = std::max<qint64>( 1, until_msecs );
}

bool AnnounceBindingTable::forget( const QUuid& uuid )
{
  const auto it = m_peers.constFind( uuid );
  if( it == m_peers.cend() )
    return false;
  for( const QByteArray& id : it->ids )
  {
    if( m_uuidOfId.value( id ) == uuid )
      m_uuidOfId.remove( id );
  }
  const bool had_ids = !it->ids.isEmpty();
  m_peers.erase( it );
  return had_ids;
}

bool AnnounceBindingTable::expire( qint64 now_msecs )
{
  QList<QUuid> due;
  for( auto it = m_peers.cbegin(); it != m_peers.cend(); ++it )
  {
    if( it->releaseAtMsecs != 0 && it->releaseAtMsecs <= now_msecs )
      due.append( it.key() );
  }
  bool changed = false;
  for( const QUuid& uuid : std::as_const( due ) )
    changed = forget( uuid ) || changed;
  return changed;
}

QUuid AnnounceBindingTable::uuidOf( const QByteArray& id ) const
{
  return m_uuidOfId.value( id );
}

QList<QByteArray> AnnounceBindingTable::idsOf( const QUuid& uuid ) const
{
  return m_peers.value( uuid ).ids;
}

bool AnnounceBindingTable::hasStamps( const QUuid& uuid ) const
{
  return m_peers.contains( uuid );
}

QDateTime AnnounceBindingTable::profileVersion( const QUuid& uuid ) const
{
  return m_peers.value( uuid ).profileVersion;
}

QDateTime AnnounceBindingTable::avatarVersion( const QUuid& uuid ) const
{
  return m_peers.value( uuid ).avatarVersion;
}

QHash<QByteArray, QUuid> AnnounceBindingTable::bindings() const
{
  return m_uuidOfId;
}

int AnnounceBindingTable::size() const noexcept
{
  return static_cast<int>( m_peers.size() );
}
