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


#include "RelayEnvelopeHold.h"

#include <algorithm>

bool RelayEnvelopeHold::hold( const QUuid& origin_uuid, VNumber via_user_id, const Message& message, qint64 now_msecs, const Limits& limits, int* dropped_out )
{
  Q_ASSERT( dropped_out );
  *dropped_out = 0;
  if( limits.maxTotal <= 0 || limits.maxPerOrigin <= 0 || limits.maxPerNeighbour <= 0 || limits.maxBytes <= 0 || limits.maxBytesPerNeighbour <= 0 )
    return false;
  const Entry entry{ via_user_id, message, now_msecs };
  if( bytesOf( entry ) > limits.maxBytes || bytesOf( entry ) > limits.maxBytesPerNeighbour )
    return false;

  // **A neighbour makes room only from what it delivered itself**: the
  // origin is whatever the envelope claims and the sizes are the sender's
  // choice, so a bound met evicts this neighbour's own oldest entry, and
  // when it has none to give, nothing is held -- what others delivered
  // stays.
  int dropped = 0;
  if( sizeFor( origin_uuid ) >= limits.maxPerOrigin )
  {
    if( !dropOldestOf( origin_uuid, via_user_id ) )
      return false; // that origin's held envelopes all came by other links
    ++dropped;
  }
  if( sizeVia( via_user_id ) >= limits.maxPerNeighbour )
  {
    dropOldest( via_user_id );
    ++dropped;
  }
  while( bytesVia( via_user_id ) + bytesOf( entry ) > limits.maxBytesPerNeighbour )
  {
    dropOldest( via_user_id ); // it holds some, or the envelope alone would have been refused above
    ++dropped;
  }
  while( m_size + 1 > limits.maxTotal || m_bytes + bytesOf( entry ) > limits.maxBytes )
  {
    if( sizeVia( via_user_id ) == 0 )
    {
      *dropped_out = dropped;
      return false; // full of others' envelopes: this one goes as it always went
    }
    dropOldest( via_user_id );
    ++dropped;
  }
  m_byOrigin[ origin_uuid ].append( entry );
  ++m_size;
  m_bytes += bytesOf( entry );
  *dropped_out = dropped;
  return true;
}

bool RelayEnvelopeHold::dropOldestOf( const QUuid& origin_uuid, VNumber via_user_id )
{
  const auto origin = m_byOrigin.find( origin_uuid );
  if( origin == m_byOrigin.end() )
    return false;
  QList<Entry>& entries = origin.value();
  const auto it = std::ranges::find( entries, via_user_id, &Entry::viaUserId ); // arrival order: the first is the oldest
  if( it == entries.end() )
    return false;
  m_bytes -= bytesOf( *it );
  entries.erase( it );
  --m_size;
  if( entries.isEmpty() )
    m_byOrigin.erase( origin );
  return true;
}

QList<RelayEnvelopeHold::Entry> RelayEnvelopeHold::take( const QUuid& origin_uuid )
{
  QList<Entry> entries = m_byOrigin.take( origin_uuid );
  m_size -= static_cast<int>( entries.size() );
  for( const Entry& entry : std::as_const( entries ) )
    m_bytes -= bytesOf( entry );
  return entries;
}

int RelayEnvelopeHold::expire( qint64 now_msecs, qint64 hold_msecs )
{
  int dropped = 0;
  for( auto it = m_byOrigin.begin(); it != m_byOrigin.end(); )
  {
    QList<Entry>& entries = it.value();
    while( !entries.isEmpty() && now_msecs - entries.first().heldAtMsecs >= hold_msecs )
    {
      m_bytes -= bytesOf( entries.first() );
      entries.removeFirst();
      --m_size;
      ++dropped;
    }
    it = entries.isEmpty() ? m_byOrigin.erase( it ) : std::next( it );
  }
  return dropped;
}

int RelayEnvelopeHold::sizeVia( VNumber via_user_id ) const
{
  int count = 0;
  for( const QList<Entry>& entries : m_byOrigin )
    count += static_cast<int>( std::ranges::count( entries, via_user_id, &Entry::viaUserId ) );
  return count;
}

qint64 RelayEnvelopeHold::bytesVia( VNumber via_user_id ) const
{
  qint64 bytes = 0;
  for( const QList<Entry>& entries : m_byOrigin )
  {
    for( const Entry& entry : entries )
    {
      if( entry.viaUserId == via_user_id )
        bytes += bytesOf( entry );
    }
  }
  return bytes;
}

void RelayEnvelopeHold::dropOldest( VNumber via_user_id )
{
  // Few entries (the caller's total, tens): a scan, no second index to keep in step.
  auto oldest_origin = m_byOrigin.end();
  qsizetype oldest_index = -1;
  for( auto it = m_byOrigin.begin(); it != m_byOrigin.end(); ++it )
  {
    const QList<Entry>& entries = it.value();
    for( qsizetype index = 0; index < entries.size(); ++index )
    {
      if( via_user_id != ID_INVALID && entries.at( index ).viaUserId != via_user_id )
        continue;
      if( oldest_index < 0 || entries.at( index ).heldAtMsecs < oldest_origin.value().at( oldest_index ).heldAtMsecs )
      {
        oldest_origin = it;
        oldest_index = index;
      }
      break; // arrival order within an origin: the first that matches is that origin's oldest
    }
  }
  if( oldest_index < 0 )
    return;
  m_bytes -= bytesOf( oldest_origin.value().at( oldest_index ) );
  oldest_origin.value().removeAt( oldest_index );
  --m_size;
  if( oldest_origin.value().isEmpty() )
    m_byOrigin.erase( oldest_origin );
}
