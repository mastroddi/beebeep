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

#include "RelayEnvelopeTracker.h"

#include <algorithm>

RelayEnvelopeTracker::RelayEnvelopeTracker( int max_age_ticks, int max_entries )
  : m_maxAgeTicks( max_age_ticks )
  , m_maxEntries( max_entries )
{
}

void RelayEnvelopeTracker::recordOriginated( const QUuid& envelope_id, VNumber final_recipient_id, const QUuid& final_recipient_uuid, VNumber next_hop_id, const Message& inner_message )
{
  Entry entry;
  entry.finalRecipientId = final_recipient_id;
  entry.finalRecipientUuid = final_recipient_uuid;
  entry.nextHopId = next_hop_id;
  entry.innerMessage = inner_message;
  insert( envelope_id, entry );
}

void RelayEnvelopeTracker::recordForwarded( const QUuid& envelope_id, const QUuid& final_recipient_uuid, VNumber next_hop_id, VNumber previous_hop_id )
{
  Entry entry;
  entry.finalRecipientUuid = final_recipient_uuid;
  entry.nextHopId = next_hop_id;
  entry.previousHopId = previous_hop_id;
  insert( envelope_id, entry );
}

std::optional<RelayEnvelopeTracker::Entry> RelayEnvelopeTracker::takeIfHandedTo( const QUuid& envelope_id, VNumber refusing_hop_id )
{
  const auto it = m_entries.constFind( envelope_id );
  if( it == m_entries.constEnd() || it->nextHopId != refusing_hop_id )
    return std::nullopt;

  Entry entry = it.value();
  m_entries.erase( it );
  m_insertionOrder.removeOne( envelope_id );
  return entry;
}

void RelayEnvelopeTracker::setMaxEntries( int max_entries )
{
  m_maxEntries = std::max( 1, max_entries );
  while( m_insertionOrder.size() > m_maxEntries )
    m_entries.remove( m_insertionOrder.takeFirst() );
}

void RelayEnvelopeTracker::onTick()
{
  ++m_currentTick;
  while( !m_insertionOrder.isEmpty() )
  {
    const QUuid oldest = m_insertionOrder.first();
    const auto it = m_entries.constFind( oldest );
    if( it != m_entries.constEnd() && m_currentTick - it->recordedAtTick < static_cast<quint64>( m_maxAgeTicks ) )
      break;

    m_entries.remove( oldest );
    m_insertionOrder.removeFirst();
  }
}

int RelayEnvelopeTracker::size() const noexcept
{
  return static_cast<int>( m_entries.size() );
}

void RelayEnvelopeTracker::insert( const QUuid& envelope_id, Entry entry )
{
  if( envelope_id.isNull() )
    return;

  if( m_entries.contains( envelope_id ) )
    m_insertionOrder.removeOne( envelope_id );

  entry.recordedAtTick = m_currentTick;
  m_entries.insert( envelope_id, entry );
  m_insertionOrder.append( envelope_id );

  while( m_insertionOrder.size() > m_maxEntries )
    m_entries.remove( m_insertionOrder.takeFirst() );
}
