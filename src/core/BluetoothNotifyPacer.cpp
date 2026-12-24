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

#include "BluetoothNotifyPacer.h"

#include "Log.h"

#include <QTimer>

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{

/**
 * The least share of the pace: at the default one a file's 64 KiB frame then
 * takes about 12 s, still under the pong timeout (21 s) a message behind it
 * is judged by.
 */
constexpr double c_leastShare = 0.25;
constexpr double c_shareRegained = 0.125;     ///< Given back at a time...
constexpr int c_sentBeforeRegaining = 1024;   ///< ...after this many notifications with none missed: about half a megabyte.

} // anonymous namespace

BluetoothNotifyPacer::BluetoothNotifyPacer( Sink sink, QObject* parent )
  : QObject( parent )
  , m_sink( std::move( sink ) )
  , mp_timer( new QTimer( this ) )
  , m_burst( MeshConfig().bluetoothNotifyBurst )
  , m_perSecond( MeshConfig().bluetoothNotifyPerSecond )
  , m_allowance( m_burst )
{
  setObjectName( "BluetoothNotifyPacer" );
  mp_timer->setSingleShot( true );
  mp_timer->setTimerType( Qt::PreciseTimer );
  connect( mp_timer, &QTimer::timeout, this, &BluetoothNotifyPacer::pump );
  m_refillClock.start();
}

void BluetoothNotifyPacer::setConfig( const MeshConfig& config )
{
  m_burst = std::max( 1, config.bluetoothNotifyBurst );
  m_perSecond = std::max( 0, config.bluetoothNotifyPerSecond );
  m_allowance = std::min( m_allowance, currentBurst() );
  pump();
}

void BluetoothNotifyPacer::enqueue( const QBluetoothUuid& characteristic, const QByteArray& value )
{
  m_waiting.append( Notification{ characteristic, value } );
  if( !mp_timer->isActive() )
    pump();
}

bool BluetoothNotifyPacer::hasRoom() const noexcept
{
  return m_perSecond == 0 || static_cast<double>( m_waiting.size() ) < currentBurst();
}

qsizetype BluetoothNotifyPacer::waitingCount() const noexcept
{
  return m_waiting.size();
}

void BluetoothNotifyPacer::clear()
{
  mp_timer->stop();
  if( !m_waiting.isEmpty() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link is gone with" << m_waiting.size() << "notification(s) still waiting";
  m_waiting.clear();
}

void BluetoothNotifyPacer::hurryOut()
{
  mp_timer->stop();
  if( m_waiting.size() > m_burst )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link closes:" << m_waiting.size() - 1 << "notification(s) dropped, only the last goes";
    m_waiting.remove( 0, m_waiting.size() - 1 );
  }
  m_allowance = 0.0;
  while( !m_waiting.isEmpty() )
  {
    const Notification notification = m_waiting.takeFirst();
    m_sink( notification.characteristic, notification.value );
  }
}

void BluetoothNotifyPacer::notePeerMissedChunks()
{
  m_share = std::max( c_leastShare, m_share / 2.0 );
  m_sentSinceShareChange = 0;
  m_allowance = std::min( m_allowance, currentBurst() );
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the central missed some of our notifications -- at most" << currentPerSecond() << "a second from now on";
}

double BluetoothNotifyPacer::currentPerSecond() const noexcept
{
  return m_perSecond * m_share;
}

double BluetoothNotifyPacer::currentBurst() const noexcept
{
  return std::max( 1.0, m_burst * m_share );
}

void BluetoothNotifyPacer::noteSent()
{
  if( m_share >= 1.0 || ++m_sentSinceShareChange < c_sentBeforeRegaining )
    return;
  m_share = std::min( 1.0, m_share + c_shareRegained );
  m_sentSinceShareChange = 0;
}

void BluetoothNotifyPacer::pump()
{
  const bool had_room = hasRoom();
  const double elapsed_secs = static_cast<double>( m_refillClock.nsecsElapsed() ) / 1e9;
  m_refillClock.start();
  m_allowance = std::min( currentBurst(), m_allowance + elapsed_secs * currentPerSecond() );

  while( !m_waiting.isEmpty() && ( m_perSecond == 0 || m_allowance >= 1.0 ) )
  {
    // Taken off first: the stack may report the link's end inside the write, and that clears the queue.
    const Notification notification = m_waiting.takeFirst();
    if( m_perSecond > 0 )
      m_allowance -= 1.0;
    m_sink( notification.characteristic, notification.value );
    noteSent();
  }

  if( !m_waiting.isEmpty() )
    mp_timer->start( std::max( 1, static_cast<int>( std::ceil( ( 1.0 - m_allowance ) * 1000.0 / currentPerSecond() ) ) ) );
  if( !had_room && hasRoom() )
    emit roomMade();
}
