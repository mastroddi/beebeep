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

#include "RelayEnvelopeDeduplicator.h"

RelayEnvelopeDeduplicator::RelayEnvelopeDeduplicator( int max_age_ticks, int max_entries )
  : m_maxAgeTicks( max_age_ticks )
  , m_maxEntries( max_entries )
{
}

bool RelayEnvelopeDeduplicator::recordIfNew( const QUuid& envelope_id )
{
  if( envelope_id.isNull() )
    return true;

  if( m_recordedAtTick.contains( envelope_id ) )
    return false;

  m_recordedAtTick.insert( envelope_id, m_currentTick );
  m_insertionOrder.append( envelope_id );

  while( m_insertionOrder.size() > m_maxEntries )
    m_recordedAtTick.remove( m_insertionOrder.takeFirst() );
  return true;
}

void RelayEnvelopeDeduplicator::onTick()
{
  ++m_currentTick;
  while( !m_insertionOrder.isEmpty() && m_currentTick - m_recordedAtTick.value( m_insertionOrder.first() ) >= static_cast<quint64>( m_maxAgeTicks ) )
    m_recordedAtTick.remove( m_insertionOrder.takeFirst() );
}

int RelayEnvelopeDeduplicator::size() const noexcept
{
  return static_cast<int>( m_recordedAtTick.size() );
}
