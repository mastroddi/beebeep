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
#include "SmartSearchProgress.h"

#include <algorithm>
#include <utility>

void SmartSearchProgress::start( bool asked, const SearchMechanisms& ways, const Windows& windows, SearchDistance distance, quint32 ask, const QSet<VNumber>& reachable,
                                 bool one_network )
{
  if( ways.bluetooth )
    m_bluetoothTicks = std::max( m_bluetoothTicks, std::max( windows.minimum, windows.bluetooth ) );
  if( ways.multicast )
    m_multicastTicks = std::max( m_multicastTicks, windows.minimum );
  if( !asked )
    return; // nobody waits for it: its ways are stopped, nothing is shown

  if( !isSearching() )
  {
    const quint32 serial = m_progress.serial + 1;
    m_progress = SearchProgress();
    m_progress.state = SearchProgress::State::Searching;
    m_progress.serial = serial;
    m_progress.distance = distance;
    m_progress.oneNetwork = one_network;
    m_reachableAtStart = reachable;
    m_run = SearchRunProgress();
    m_elapsedTicks = 0;
    m_measuredTotal = -1;
    m_network = false;
  }
  m_minimumWindow = windows.minimum;
  m_silenceWindow = windows.silence;
  m_minimumTicks = std::max( m_minimumTicks, windows.minimum );
  if( ways.network )
  {
    m_progress.oneNetwork = m_progress.oneNetwork && one_network;
    m_progress.distance = m_network ? std::max( m_progress.distance, distance ) : distance;
    m_progress.byNetwork = true;
    m_network = true;
    m_ask = ask;
    m_silentTicks = 0;
    if( m_run.isOver() )
      m_run = SearchRunProgress(); // asked again: the last run's end is not this one's
  }
  measure();
}

void SmartSearchProgress::restartNetwork( SearchDistance distance, quint32 ask )
{
  if( !isSearching() )
    return;
  m_run = SearchRunProgress();
  m_ask = ask;
  m_silentTicks = 0;
  m_network = true;
  m_minimumTicks = std::max( m_minimumTicks, m_minimumWindow );
  m_progress.distance = distance;
  forgetMeasure();
}

void SmartSearchProgress::forgetMeasure()
{
  m_measuredTotal = -1;
  m_progress.permille = SearchProgress::c_unknown;
  m_progress.secondsLeft = SearchProgress::c_unknown;
  m_progress.addressesAsked = 0;
}

bool SmartSearchProgress::noteRun( const SearchRunProgress& run )
{
  if( !isSearching() || !m_network || run.ask < m_ask || m_run.isOver() )
    return false; // another search's, or one nobody asked for after this one's end
  m_run = run;
  m_silentTicks = 0;
  if( run.phase == SearchRunProgress::Phase::NetworkGone )
    forgetMeasure(); // what was asked was the old network's
  measure();
  return true;
}

SmartSearchProgress::Due SmartSearchProgress::endBluetooth()
{
  Due due;
  if( m_bluetoothTicks <= m_minimumTicks )
    return due; // no more than that was left to it
  m_bluetoothTicks = m_minimumTicks;
  due.stopBluetooth = m_bluetoothTicks == 0;
  finishIfOver( &due );
  measure();
  return due;
}

SmartSearchProgress::Due SmartSearchProgress::tick( const QSet<VNumber>& reachable )
{
  Due due;
  if( m_bluetoothTicks > 0 )
    due.stopBluetooth = --m_bluetoothTicks == 0;
  if( m_multicastTicks > 0 )
    due.stopMulticast = --m_multicastTicks == 0;
  if( !isSearching() )
    return due;

  ++m_elapsedTicks;
  if( m_minimumTicks > 0 )
    --m_minimumTicks;
  m_progress.foundUsers = foundUsers( reachable, m_reachableAtStart );
  if( m_network && !m_run.isOver() )
    ++m_silentTicks;
  finishIfOver( &due );
  measure();
  return due;
}

SmartSearchProgress::Due SmartSearchProgress::stop()
{
  Due due;
  if( !isSearching() )
    return due;
  due.stopBluetooth = std::exchange( m_bluetoothTicks, 0 ) > 0;
  due.stopMulticast = std::exchange( m_multicastTicks, 0 ) > 0;
  m_minimumTicks = 0;
  m_network = false;
  m_progress.state = SearchProgress::State::Stopped;
  return due;
}

bool SmartSearchProgress::isSearching() const noexcept
{
  return m_progress.state == SearchProgress::State::Searching;
}

bool SmartSearchProgress::isNetworkRunning() const noexcept
{
  return isSearching() && m_network;
}

const SearchProgress& SmartSearchProgress::progress() const noexcept
{
  return m_progress;
}

QSet<VNumber> SmartSearchProgress::foundUsers( const QSet<VNumber>& reachable, const QSet<VNumber>& reachable_at_start )
{
  return reachable - reachable_at_start;
}

bool SmartSearchProgress::isNetworkOver() const noexcept
{
  // No report at all once the minimum is past, or none for too long: no network to ask.
  return !m_network || m_run.isOver() || m_run.phase == SearchRunProgress::Phase::None || ( m_silenceWindow > 0 && m_silentTicks >= m_silenceWindow );
}

void SmartSearchProgress::finishIfOver( Due* due )
{
  if( !isSearching() || m_minimumTicks > 0 || m_bluetoothTicks > 0 || m_multicastTicks > 0 || !isNetworkOver() )
    return;
  m_network = false;
  m_progress.state = SearchProgress::State::Finished;
  m_progress.permille = SearchProgress::c_fullPermille;
  m_progress.secondsLeft = 0;
  due->finished = true;
}

void SmartSearchProgress::measure()
{
  if( !isSearching() )
    return;
  if( m_run.total > 0 )
    m_progress.addressesAsked = m_run.sent;
  if( m_network && ( m_run.phase == SearchRunProgress::Phase::None || m_run.phase == SearchRunProgress::Phase::Waiting
                     || m_run.phase == SearchRunProgress::Phase::NetworkGone ) )
    return; // how much there is to ask is not known yet: what was shown stays

  // The longest way says how long is left, and its own measure is the bar's.
  const int windows_left = std::max( { m_minimumTicks, m_bluetoothTicks, m_multicastTicks } );
  const int network_left = m_network && !m_run.isOver() ? static_cast<int>( ( std::max<qint64>( 0, m_run.msecsLeft ) + 999 ) / 1000 ) : 0;
  const bool by_addresses = m_network && m_run.total > 0 && network_left > 0 && network_left >= windows_left;
  m_progress.secondsLeft = std::max( windows_left, network_left );
  const int measured = by_addresses ? static_cast<int>( qint64( m_run.done ) * SearchProgress::c_fullPermille / m_run.total )
                                    : m_elapsedTicks * SearchProgress::c_fullPermille / std::max( 1, m_elapsedTicks + m_progress.secondsLeft );
  const int total = m_network ? m_run.total : 0;
  m_progress.permille = total == m_measuredTotal ? std::max( m_progress.permille, measured ) : measured;
  m_measuredTotal = total;
}
