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

#include "SmartUnreachedAnswer.h"

#include <algorithm>

void SmartUnreachedAnswer::setConfig( int first_secs, int max_secs, qint64 forget_msecs ) noexcept
{
  m_firstMsecs = static_cast<qint64>( std::max( first_secs, 0 ) ) * 1000;
  m_maxMsecs = std::max( m_firstMsecs, static_cast<qint64>( std::max( max_secs, 0 ) ) * 1000 );
  m_forgetMsecs = std::max<qint64>( forget_msecs, 1 );
}

void SmartUnreachedAnswer::noteHeard( const QByteArray& id, const NetworkAddress& address, bool new_here, qint64 now_msecs )
{
  Entry& entry = m_entries[ id ];
  entry.address = address;
  entry.lastHeardMsecs = now_msecs;
  if( new_here )
  {
    entry.unreached = false;
    entry.intervalMsecs = 0;
    entry.nextAtMsecs = 0;
  }
  dropOld( now_msecs );
}

void SmartUnreachedAnswer::noteDialFailed( const NetworkAddress& address )
{
  for( Entry& entry : m_entries )
  {
    if( entry.unreached || entry.address != address )
      continue;
    entry.unreached = true;
    entry.intervalMsecs = m_firstMsecs;
    entry.nextAtMsecs = 0;
  }
}

void SmartUnreachedAnswer::noteLinked( const QByteArray& id )
{
  const auto it = m_entries.find( id );
  if( it == m_entries.end() )
    return;
  it->unreached = false;
  it->intervalMsecs = 0;
  it->nextAtMsecs = 0;
}

void SmartUnreachedAnswer::forget( const QByteArray& id )
{
  m_entries.remove( id );
}

bool SmartUnreachedAnswer::answersNow( const QByteArray& id, qint64 now_msecs )
{
  if( m_firstMsecs <= 0 )
    return false;
  const auto it = m_entries.find( id );
  if( it == m_entries.end() || !it->unreached || now_msecs < it->nextAtMsecs )
    return false;

  it->nextAtMsecs = now_msecs + it->intervalMsecs;
  it->intervalMsecs = std::min( it->intervalMsecs * 2, m_maxMsecs );
  return true;
}

int SmartUnreachedAnswer::unreachedCount() const noexcept
{
  return static_cast<int>( std::ranges::count_if( m_entries, []( const Entry& entry ) { return entry.unreached; } ) );
}

void SmartUnreachedAnswer::dropOld( qint64 now_msecs )
{
  // A sweep at most once a forget period: one call per accepted Announce stays cheap.
  if( now_msecs - m_lastSweepMsecs < m_forgetMsecs )
    return;
  m_lastSweepMsecs = now_msecs;
  m_entries.removeIf( [ this, now_msecs ]( const QHash<QByteArray, Entry>::iterator& it ) { return now_msecs - it->lastHeardMsecs > m_forgetMsecs; } );
}
