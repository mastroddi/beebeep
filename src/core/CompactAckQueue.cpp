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

#include "CompactAckQueue.h"

#include <algorithm>

void CompactAckQueue::setLimits( qint64 delay_msecs, int max_ids ) noexcept
{
  m_delayMsecs = std::max<qint64>( 0, delay_msecs );
  m_maxIds = std::clamp( max_ids, 1, c_maxIdsPerAck );
}

void CompactAckQueue::add( const QUuid& user, quint32 message_id, qint64 now_msecs )
{
  if( user.isNull() )
    return;

  auto [ it, inserted ] = m_pending.try_emplace( user );
  if( inserted )
    it->second.firstAtMsecs = now_msecs;
  if( !it->second.ids.contains( message_id ) )
    it->second.ids.append( message_id );
}

QList<CompactAckQueue::Ack> CompactAckQueue::takeDue( qint64 now_msecs )
{
  QList<Ack> acks;
  for( auto it = m_pending.begin(); it != m_pending.end(); )
  {
    Pending& pending = it->second;
    const bool waited = now_msecs - pending.firstAtMsecs >= m_delayMsecs;
    while( !pending.ids.isEmpty() && ( waited || pending.ids.size() >= m_maxIds ) )
    {
      const qsizetype count = std::min<qsizetype>( pending.ids.size(), m_maxIds );
      acks.append( Ack{ it->first, pending.ids.first( count ) } );
      pending.ids.remove( 0, count );
    }
    // What a full ack left behind keeps its first id's time: it leaves when that one has waited.
    if( pending.ids.isEmpty() )
      it = m_pending.erase( it );
    else
      ++it;
  }
  return acks;
}

void CompactAckQueue::forget( const QUuid& user )
{
  m_pending.erase( user );
}
