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

#include "FileTransferLookupBatcher.h"

#include <algorithm>

FileTransferLookupBatcher::Outcome FileTransferLookupBatcher::add( VNumber peer_id, FileTransferRecord::Direction direction, const QUuid& message_id,
                                                                    FileSizeType offset )
{
  const Key key( peer_id, direction );
  if( const auto in_flight = m_inFlight.find( key ); in_flight != m_inFlight.end() )
  {
    if( const auto pending = in_flight.value().find( message_id ); pending != in_flight.value().end() )
    {
      pending.value() = std::max( pending.value(), offset );
      return Outcome::AlreadyPending;
    }
  }

  QHash<QUuid, FileSizeType>& collected = m_collected[ key ];
  if( const auto pending = collected.find( message_id ); pending != collected.end() )
  {
    pending.value() = std::max( pending.value(), offset );
    return Outcome::AlreadyPending;
  }

  const qsizetype in_flight_count = m_inFlight.value( key ).size();
  const int bound = ( direction == FileTransferRecord::Direction::Send ) ? c_maxSendLookupsPerPeer : c_maxReceiveLookupsPerPeer;
  if( collected.size() + in_flight_count >= bound )
  {
    if( collected.isEmpty() )
      m_collected.remove( key ); // operator[] above made it
    ++m_droppedCount;
    return Outcome::Dropped;
  }

  collected.insert( message_id, offset );
  return Outcome::Collected;
}

QList<FileTransferLookupBatcher::Batch> FileTransferLookupBatcher::takeCollected()
{
  QList<Batch> batches;
  batches.reserve( m_collected.size() );
  for( auto it = m_collected.cbegin(); it != m_collected.cend(); ++it )
  {
    Batch batch;
    batch.peerId = it.key().first;
    batch.direction = it.key().second;
    batch.messageIds = it.value().keys();
    m_inFlight[ it.key() ].insert( it.value() );
    batches.append( batch );
  }
  m_collected.clear();
  return batches;
}

QHash<QUuid, FileSizeType> FileTransferLookupBatcher::answered( VNumber peer_id, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids )
{
  QHash<QUuid, FileSizeType> offsets;
  const auto it = m_inFlight.find( Key( peer_id, direction ) );
  if( it == m_inFlight.end() )
    return offsets;

  for( const QUuid& message_id : message_ids )
  {
    if( const auto pending = it.value().constFind( message_id ); pending != it.value().constEnd() )
    {
      offsets.insert( message_id, pending.value() );
      it.value().erase( pending );
    }
  }
  if( it.value().isEmpty() )
    m_inFlight.erase( it );
  return offsets;
}
