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

#include "SmartAnnounceSchedule.h"

#include <algorithm>
#include <limits>

SmartAnnounceSchedule::SmartAnnounceSchedule( const AnnounceConfig& config, MonotonicClock clock, RandomBelow random )
 : m_config( config ),
   m_clock( std::move( clock ) ),
   m_random( std::move( random ) )
{
}

void SmartAnnounceSchedule::setConfig( const AnnounceConfig& config )
{
  m_config = config;
}

void SmartAnnounceSchedule::start()
{
  if( m_isRunning && m_nextIsBurstEntry )
    return;

  const qint64 now_msecs = m_clock();
  m_isRunning = true;
  m_nextIsBurstEntry = true;
  m_newHerePending = true;
  m_nextRenewalAtMsecs = now_msecs;
  m_burstRemainingAtMsecs = { now_msecs + jittered( m_config.startSecondMsecs ), now_msecs + jittered( m_config.startThirdMsecs ) };
  std::sort( m_burstRemainingAtMsecs.begin(), m_burstRemainingAtMsecs.end() );
  // The burst serves any request still waiting.
  m_immediatePending = false;
  m_immediateDeferred = false;
}

void SmartAnnounceSchedule::stop() noexcept
{
  m_isRunning = false;
  m_nextIsBurstEntry = false;
  m_nextRenewalAtMsecs = -1;
  m_burstRemainingAtMsecs.clear();
  m_newHerePending = false;
  m_immediatePending = false;
  m_immediateDeferred = false;
}

bool SmartAnnounceSchedule::requestImmediate( bool new_here )
{
  if( !m_isRunning )
    return false;

  m_newHerePending = m_newHerePending || new_here;
  const qint64 now_msecs = m_clock();
  if( m_lastImmediateAtMsecs >= 0 && now_msecs - m_lastImmediateAtMsecs < m_config.immediateCooldownMsecs )
  {
    m_immediateDeferred = true; // at most one deferral: further requests coalesce into it
    return false;
  }

  m_lastImmediateAtMsecs = now_msecs;
  m_immediatePending = true;
  return true;
}

std::optional<SmartAnnounceSchedule::Due> SmartAnnounceSchedule::takeDue( int heard_peers )
{
  if( !m_isRunning )
    return std::nullopt;

  const qint64 now_msecs = m_clock();
  if( m_immediateDeferred && now_msecs - m_lastImmediateAtMsecs >= m_config.immediateCooldownMsecs )
  {
    m_immediateDeferred = false;
    m_immediatePending = true;
    m_lastImmediateAtMsecs = now_msecs;
  }

  const bool renewal_due = m_nextRenewalAtMsecs >= 0 && now_msecs >= m_nextRenewalAtMsecs;
  if( !renewal_due && !m_immediatePending )
    return std::nullopt;

  // At most double: see the class comment for why the invariant needs it.
  qint64 period_msecs = targetPeriodMsecs( heard_peers );
  if( m_periodMsecs > 0 )
    period_msecs = std::min( period_msecs, 2 * m_periodMsecs );
  m_periodMsecs = period_msecs;

  Due due;
  const qint64 validity_secs = ( static_cast<qint64>( m_config.validityFactor ) * period_msecs + 999 ) / 1000;
  due.validitySecs = static_cast<quint32>( std::clamp<qint64>( validity_secs, 1, std::numeric_limits<quint32>::max() ) );
  due.newHere = m_newHerePending;
  m_newHerePending = false;
  m_immediatePending = false;

  // An immediate Announce inside the burst leaves the burst alone; outside
  // it, the renewal waits a whole period from it.
  if( renewal_due || !m_nextIsBurstEntry )
  {
    m_nextIsBurstEntry = !m_burstRemainingAtMsecs.isEmpty();
    m_nextRenewalAtMsecs = m_nextIsBurstEntry ? m_burstRemainingAtMsecs.takeFirst() : now_msecs + jittered( period_msecs );
  }
  return due;
}

qint64 SmartAnnounceSchedule::msecsUntilDue() const
{
  if( !m_isRunning )
    return -1;
  if( m_immediatePending )
    return 0;

  const qint64 now_msecs = m_clock();
  qint64 until_msecs = -1;
  if( m_nextRenewalAtMsecs >= 0 )
    until_msecs = std::max<qint64>( 0, m_nextRenewalAtMsecs - now_msecs );
  if( m_immediateDeferred )
  {
    const qint64 deferred_msecs = std::max<qint64>( 0, m_lastImmediateAtMsecs + m_config.immediateCooldownMsecs - now_msecs );
    until_msecs = until_msecs < 0 ? deferred_msecs : std::min( until_msecs, deferred_msecs );
  }
  return until_msecs;
}

bool SmartAnnounceSchedule::answersNewcomer( bool new_here, DiscoveryPeerMemory::Heard heard ) noexcept
{
  return new_here && heard != DiscoveryPeerMemory::Heard::Renewal;
}

bool SmartAnnounceSchedule::dialsAnnouncer( bool new_here, DiscoveryPeerMemory::Heard heard ) noexcept
{
  return new_here || heard != DiscoveryPeerMemory::Heard::Renewal;
}

qint64 SmartAnnounceSchedule::bootstrapDelayMsecs( int heard_peers ) const
{
  const qint64 bound_msecs = static_cast<qint64>( std::max( heard_peers, 0 ) ) * 1000 / m_config.bootstrapPeersPerSecond;
  if( bound_msecs <= 0 )
    return 0;
  return m_random( static_cast<quint32>( std::min<qint64>( bound_msecs, std::numeric_limits<quint32>::max() ) ) );
}

qint64 SmartAnnounceSchedule::jittered( qint64 msecs ) const
{
  if( msecs <= 0 )
    return 0;

  // Uniform over [msecs x jitter %, msecs], to the millisecond.
  const qint64 lower_msecs = msecs * m_config.renewalJitterMinPercent / 100;
  const qint64 span_msecs = std::min<qint64>( msecs - lower_msecs, std::numeric_limits<quint32>::max() - 1 );
  return lower_msecs + m_random( static_cast<quint32>( span_msecs + 1 ) );
}

qint64 SmartAnnounceSchedule::targetPeriodMsecs( int heard_peers ) const noexcept
{
  const qint64 by_budget_msecs = static_cast<qint64>( std::max( heard_peers, 0 ) ) * 1000 / m_config.domainBudgetPerSecond;
  return std::max<qint64>( m_config.periodMinMsecs, by_budget_msecs );
}
