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

#include "KeepaliveSchedule.h"

#include <algorithm>

KeepaliveSchedule::KeepaliveSchedule( int native_connections, int budget_packets_per_second, int callee_ping_idle_msecs, int max_adopted_interval_msecs,
                                      int heard_ping_idle_msecs ) noexcept
 : m_nativeConnections( std::max( 0, native_connections ) ),
   m_budgetPacketsPerSecond( std::max( 0, budget_packets_per_second ) ),
   m_calleePingIdleMsecs( std::max( 0, callee_ping_idle_msecs ) ),
   m_maxAdoptedIntervalMsecs( std::max( 0, max_adopted_interval_msecs ) ),
   m_heardPingIdleMsecs( std::max( 0, heard_ping_idle_msecs ) )
{
}

qint64 KeepaliveSchedule::maxAdoptedIntervalMsecs( int fallback_msecs ) const noexcept
{
  return m_maxAdoptedIntervalMsecs > 0 ? m_maxAdoptedIntervalMsecs : std::max( 0, fallback_msecs );
}

qint64 KeepaliveSchedule::scaled( int base_ping_idle_msecs, qint64 interval_msecs, int base_value ) noexcept
{
  const qint64 base = std::max( 1, base_ping_idle_msecs );
  return std::max<qint64>( base_value, static_cast<qint64>( base_value ) * std::max( base, interval_msecs ) / base );
}

qint64 KeepaliveSchedule::callerPingIdleMsecs( int base_ping_idle_msecs ) const noexcept
{
  const qint64 base = std::max( 1, base_ping_idle_msecs );
  if( m_budgetPacketsPerSecond <= 0 )
    return base;

  // Rounded up: at the budget's edge the interval may cost a packet less,
  // never a packet more.
  const qint64 by_budget = ( static_cast<qint64>( c_packetsPerExchange ) * 1000 * m_nativeConnections + m_budgetPacketsPerSecond - 1 ) / m_budgetPacketsPerSecond;
  return std::max( base, by_budget );
}

qint64 KeepaliveSchedule::calleePingIdleMsecs( int base_ping_idle_msecs, int fallback_callee_ping_idle_msecs ) const noexcept
{
  const int callee_base = m_calleePingIdleMsecs > 0 ? m_calleePingIdleMsecs : fallback_callee_ping_idle_msecs;
  return callerPingIdleMsecs( base_ping_idle_msecs ) + ( static_cast<qint64>( callee_base ) - std::max( 1, base_ping_idle_msecs ) );
}

qint64 KeepaliveSchedule::pingRetryMsecs( int base_ping_idle_msecs, int base_ping_retry_msecs ) const noexcept
{
  return stretched( base_ping_idle_msecs, base_ping_retry_msecs );
}

qint64 KeepaliveSchedule::idleDeadSilenceMsecs( int base_ping_idle_msecs, int base_dead_silence_msecs ) const noexcept
{
  return stretched( base_ping_idle_msecs, base_dead_silence_msecs );
}

qint64 KeepaliveSchedule::stretched( int base_ping_idle_msecs, int base_value ) const noexcept
{
  return scaled( base_ping_idle_msecs, callerPingIdleMsecs( base_ping_idle_msecs ), base_value );
}
