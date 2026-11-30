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

#include "BluetoothGattWriteQueue.h"

#include "BluetoothGattServiceInterface.h"
#include "Log.h"

#include <QTimer>

#include <algorithm>

BluetoothGattWriteQueue::BluetoothGattWriteQueue( BluetoothGattServiceInterface& service, const QString& who, QObject* parent )
  : QObject( parent )
  , m_service( service )
  , m_who( who )
  , mp_timeoutTimer( new QTimer( this ) )
{
  setObjectName( "BluetoothGattWriteQueue" );
  mp_timeoutTimer->setSingleShot( true );
  connect( mp_timeoutTimer, &QTimer::timeout, this, &BluetoothGattWriteQueue::onTimeout );
}

void BluetoothGattWriteQueue::setConfig( const MeshConfig& config )
{
  m_timeoutMsecs = std::max( 1, config.bluetoothWriteTimeoutMsecs );
  m_withResponse = config.bluetoothWriteWithResponse != 0;
  pump(); // writes held for a confirmation go now, if no longer asked for
}

void BluetoothGattWriteQueue::enqueue( const QBluetoothUuid& characteristic, const QByteArray& value )
{
  m_writes.append( Write{ characteristic, value } );
  pump();
}

void BluetoothGattWriteQueue::onWritten( const QBluetoothUuid& characteristic )
{
  if( !m_isInFlight )
    return; // not one of ours, or given up already
  if( m_writes.constFirst().characteristic != characteristic )
    qCDebug( lcNetwork ) << qPrintable( m_who ) << "a write confirmed into" << characteristic.toString() << "while the one in flight was"
                         << m_writes.constFirst().characteristic.toString() << "-- taken as it";
  m_writes.removeFirst();
  m_isInFlight = false;
  mp_timeoutTimer->stop();
  pump();
}

void BluetoothGattWriteQueue::onWriteFailed()
{
  if( !m_isInFlight )
  {
    emit writeLost( QBluetoothUuid() ); // which one, nobody says
    return;
  }
  loseFront( "refused" );
}

qsizetype BluetoothGattWriteQueue::pendingCount() const noexcept
{
  return m_writes.size();
}

void BluetoothGattWriteQueue::pump()
{
  if( m_isInFlight || m_writes.isEmpty() )
    return;
  if( !m_withResponse )
  {
    // Nothing to wait for: every write goes to the stack now, in order, and
    // nothing confirms it. Taken off first: the stack may report inside write().
    while( !m_writes.isEmpty() && !m_isInFlight )
    {
      const Write write = m_writes.takeFirst();
      m_service.write( write.characteristic, write.value, false );
    }
    return;
  }
  m_isInFlight = true;
  mp_timeoutTimer->start( m_timeoutMsecs );
  // A copy: the stack may report a failure inside write(), and that takes the front off the list.
  const Write write = m_writes.constFirst();
  m_service.write( write.characteristic, write.value, true );
}

void BluetoothGattWriteQueue::loseFront( const char* why )
{
  mp_timeoutTimer->stop();
  const Write lost = m_writes.takeFirst();
  m_isInFlight = false;
  qCWarning( lcNetwork ) << qPrintable( m_who ) << "a write of" << lost.value.size() << "bytes into" << lost.characteristic.toString() << "is lost --" << why;
  emit writeLost( lost.characteristic );
  pump();
}

void BluetoothGattWriteQueue::onTimeout()
{
  if( !m_isInFlight )
    return;
  qCWarning( lcNetwork ) << qPrintable( m_who ) << "no confirmation for a write in" << m_timeoutMsecs << "ms";
  loseFront( "never confirmed" );
}
