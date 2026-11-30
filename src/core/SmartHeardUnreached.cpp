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


#include "SmartHeardUnreached.h"

#include <limits>

void SmartHeardUnreached::noteHeard( const QUuid& uuid, quint32 start, qint64 now_msecs )
{
  const auto entry = m_entries.find( uuid );
  if( entry != m_entries.end() && entry->start == start )
    return; // a renewal: the attempt it started is the one already tracked

  // A new start is a new process, dialed anew: what the previous one's dial
  // ended in, and whether we asked about it, no longer say anything.
  Entry fresh;
  fresh.start = start;
  fresh.heardAtMsecs = now_msecs;
  m_entries.insert( uuid, fresh );
}

void SmartHeardUnreached::noteDialEnded( const QUuid& uuid )
{
  const auto entry = m_entries.find( uuid );
  if( entry != m_entries.end() )
    entry->dialEnded = true;
}

void SmartHeardUnreached::noteReachLost( const QUuid& uuid, qint64 now_msecs )
{
  const auto entry = m_entries.find( uuid );
  if( entry == m_entries.end() )
    return;

  entry->reached = false;
  entry->dialEnded = false; // a dial that ended while we were linked is not the redial's end
  entry->heardAtMsecs = now_msecs;
}

void SmartHeardUnreached::noteAsked( const QUuid& uuid )
{
  const auto entry = m_entries.find( uuid );
  if( entry != m_entries.end() )
    entry->asked = true;
}

void SmartHeardUnreached::forget( const QUuid& uuid )
{
  m_entries.remove( uuid );
}

QList<QUuid> SmartHeardUnreached::due( qint64 now_msecs, qint64 grace_msecs, const std::function<bool( const QUuid& )>& is_unreached )
{
  QList<QUuid> due_uuids;
  for( auto it = m_entries.begin(); it != m_entries.end(); ++it )
  {
    if( it->asked || it->reached )
      continue;
    if( !it->dialEnded && now_msecs - it->heardAtMsecs < grace_msecs )
      continue; // the dial may still get there: its end has not been reported
    if( is_unreached( it.key() ) )
      due_uuids.append( it.key() );
    else
      it->reached = true;
  }
  return due_uuids;
}

VNumber SmartHeardUnreached::pickTarget( const QList<Target>& targets )
{
  const Target* best = nullptr;
  for( const Target& target : targets )
  {
    if( best == nullptr )
    {
      best = &target;
      continue;
    }
    if( target.heardOnSameInterface != best->heardOnSameInterface )
    {
      if( target.heardOnSameInterface )
        best = &target;
      continue;
    }
    // No list yet beats a list; otherwise the oldest list, so a node's
    // requests spread over its peers instead of landing on one.
    const qint64 target_at = target.lastListAtMsecs.value_or( std::numeric_limits<qint64>::min() );
    const qint64 best_at = best->lastListAtMsecs.value_or( std::numeric_limits<qint64>::min() );
    if( target_at < best_at )
      best = &target;
  }
  return best != nullptr ? best->peerId : ID_INVALID;
}
