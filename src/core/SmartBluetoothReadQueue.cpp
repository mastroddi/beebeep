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

#include "SmartBluetoothReadQueue.h"

#include <algorithm>

void SmartBluetoothReadQueue::setConfig( const MeshConfig& config ) noexcept
{
  m_intervalMsecs = std::max( 0, config.bluetoothReadIntervalMsecs );
  m_timeoutMsecs = std::max( 1, config.bluetoothReadTimeoutMsecs );
  m_queueSize = std::max( 1, config.bluetoothReadQueue );
  m_maxLinks = std::max( 1, config.bluetoothMaxLinks );
  m_rssiGateDbm = config.bluetoothRssiGateDbm;
  m_staleMsecs = qint64( std::max( 1, config.bluetoothNearbyLeaseSecs ) ) * 1000;
}

bool SmartBluetoothReadQueue::offer( const QByteArray& key, const QString& device_key, int rssi, qint64 now_msecs )
{
  if( std::ranges::any_of( m_inFlight, [ &key ]( const Candidate& candidate ) { return candidate.key == key; } ) )
    return true;

  const auto queued = std::ranges::find( m_waiting, key, &Candidate::key );
  if( rssi < m_rssiGateDbm )
  {
    // Gone weak: no longer worth a dial.
    if( queued != m_waiting.end() )
      m_waiting.erase( queued );
    return false;
  }
  if( queued != m_waiting.end() )
  {
    queued->deviceKey = device_key;
    queued->rssi = rssi;
    queued->lastHeardMsecs = now_msecs;
    return true;
  }

  dropStale( now_msecs );
  if( m_waiting.size() >= m_queueSize )
  {
    const auto weakest = std::ranges::min_element( m_waiting, {}, &Candidate::rssi );
    if( weakest->rssi >= rssi )
      return false;
    m_waiting.erase( weakest );
  }
  m_waiting.append( { key, device_key, rssi, now_msecs, 0 } );
  return true;
}

std::optional<SmartBluetoothReadQueue::Candidate> SmartBluetoothReadQueue::next( int links_up, qint64 now_msecs )
{
  dropStale( now_msecs );
  if( m_waiting.isEmpty() || !hasRoom( links_up ) )
    return std::nullopt;
  if( m_lastDialMsecs >= 0 && now_msecs - m_lastDialMsecs < m_intervalMsecs )
    return std::nullopt;

  // The first of the strongest: max_element keeps the first of equals.
  const auto nearest = std::ranges::max_element( m_waiting, {}, &Candidate::rssi );
  Candidate chosen = *nearest;
  m_waiting.erase( nearest );
  chosen.deadlineMsecs = now_msecs + m_timeoutMsecs;
  m_inFlight.append( chosen );
  m_lastDialMsecs = now_msecs;
  return chosen;
}

void SmartBluetoothReadQueue::began( const QByteArray& key, const QString& device_key, qint64 now_msecs, qint64 deadline_msecs )
{
  remove( key );
  Candidate candidate;
  candidate.key = key;
  candidate.deviceKey = device_key;
  candidate.lastHeardMsecs = now_msecs;
  candidate.deadlineMsecs = deadline_msecs;
  m_inFlight.append( candidate );
}

void SmartBluetoothReadQueue::finished( const QByteArray& key )
{
  m_inFlight.removeIf( [ &key ]( const Candidate& candidate ) { return candidate.key == key; } );
}

QList<SmartBluetoothReadQueue::Candidate> SmartBluetoothReadQueue::timedOut( qint64 now_msecs )
{
  QList<Candidate> late;
  for( const Candidate& candidate : std::as_const( m_inFlight ) )
  {
    if( now_msecs >= candidate.deadlineMsecs )
      late.append( candidate );
  }
  m_inFlight.removeIf( [ now_msecs ]( const Candidate& candidate ) { return now_msecs >= candidate.deadlineMsecs; } );
  return late;
}

void SmartBluetoothReadQueue::remove( const QByteArray& key )
{
  m_waiting.removeIf( [ &key ]( const Candidate& candidate ) { return candidate.key == key; } );
  finished( key );
}

qint64 SmartBluetoothReadQueue::nextDueMsecs( int links_up, qint64 now_msecs ) const
{
  qint64 due = -1;
  for( const Candidate& candidate : m_inFlight )
  {
    if( due < 0 || candidate.deadlineMsecs < due )
      due = candidate.deadlineMsecs;
  }
  if( !m_waiting.isEmpty() && hasRoom( links_up ) )
  {
    const qint64 dial_due = m_lastDialMsecs < 0 ? now_msecs : std::max( now_msecs, m_lastDialMsecs + m_intervalMsecs );
    if( due < 0 || dial_due < due )
      due = dial_due;
  }
  return due;
}

int SmartBluetoothReadQueue::waiting() const noexcept
{
  return static_cast<int>( m_waiting.size() );
}

bool SmartBluetoothReadQueue::contains( const QByteArray& key ) const
{
  return std::ranges::any_of( m_waiting, [ &key ]( const Candidate& candidate ) { return candidate.key == key; } )
         || std::ranges::any_of( m_inFlight, [ &key ]( const Candidate& candidate ) { return candidate.key == key; } );
}

int SmartBluetoothReadQueue::inFlight() const noexcept
{
  return static_cast<int>( m_inFlight.size() );
}

void SmartBluetoothReadQueue::dropStale( qint64 now_msecs )
{
  m_waiting.removeIf( [ this, now_msecs ]( const Candidate& candidate ) { return now_msecs - candidate.lastHeardMsecs > m_staleMsecs; } );
}

bool SmartBluetoothReadQueue::hasRoom( int links_up ) const noexcept
{
  return links_up + m_inFlight.size() < m_maxLinks;
}
