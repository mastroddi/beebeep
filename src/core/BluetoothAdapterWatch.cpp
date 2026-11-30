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


#include "BluetoothAdapterWatch.h"

#include "BluetoothLocalDeviceInterface.h"
#include "Log.h"

#include <QTimer>

#include <algorithm>

BluetoothAdapterWatch::BluetoothAdapterWatch( BluetoothLocalDeviceInterface& device, QObject* parent )
  : QObject( parent )
  , m_device( device )
  , mp_pollTimer( new QTimer( this ) )
{
  setObjectName( "BluetoothAdapterWatch" );
  connect( mp_pollTimer, &QTimer::timeout, this, &BluetoothAdapterWatch::onPoll );
}

bool BluetoothAdapterWatch::isPoweredMode( QBluetoothLocalDevice::HostMode mode ) noexcept
{
  return mode != QBluetoothLocalDevice::HostPoweredOff;
}

bool BluetoothAdapterWatch::isPowered() const noexcept
{
  return m_isPowered;
}

void BluetoothAdapterWatch::start()
{
  if( m_isStarted )
    return;
  if( !m_device.isPermitted() )
  {
    if( !m_isWaitingForPermission )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the adapter stays unopened until the Bluetooth permission is granted";
    m_isWaitingForPermission = true;
    return;
  }
  m_isWaitingForPermission = false;
  m_isStarted = true;
  m_device.start( [ this ]( QBluetoothLocalDevice::HostMode mode ) { take( mode ); } );
  if( !m_device.hasAdapter() )
  {
    noteAdapterAbsent();
    return;
  }
  if( !m_device.isValid() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no Bluetooth adapter to watch -- nothing reported";
    return;
  }
  take( m_device.hostMode() );
}

void BluetoothAdapterWatch::setConfig( const MeshConfig& config )
{
  m_pollMsecs = std::max( 1, config.bluetoothAdapterPollMsecs );
  m_absentPollMsecs = std::max( 1, config.bluetoothAdapterAbsentPollSecs ) * 1000;
  if( mp_pollTimer->isActive() )
    mp_pollTimer->start( m_isAdapterAbsent ? m_absentPollMsecs : m_pollMsecs );
}

void BluetoothAdapterWatch::setSearchProblem( BluetoothSearchProblem problem )
{
  m_hasSearchProblem = problem != BluetoothSearchProblem::None;
  reconsiderPoll();
}

void BluetoothAdapterWatch::take( QBluetoothLocalDevice::HostMode mode )
{
  if( !m_device.isValid() )
    return;
  const bool is_powered = isPoweredMode( mode );
  if( is_powered != m_isPowered )
  {
    m_isPowered = is_powered;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the Bluetooth adapter is" << ( is_powered ? "on" : "off" ) << "-- host mode" << mode;
    emit poweredChanged( is_powered );
  }
  emit poweredRead( is_powered );
  reconsiderPoll();
}

void BluetoothAdapterWatch::onPoll()
{
  if( !m_isAdapterAbsent )
  {
    take( m_device.hostMode() );
    return;
  }
  if( !m_device.hasAdapter() )
    return; // nothing to say: it was said once
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a Bluetooth adapter has appeared";
  // **Deliberately opened again**: the device opened with no adapter stays invalid, whatever is plugged in since.
  m_isAdapterAbsent = false;
  m_isStarted = false;
  mp_pollTimer->stop();
  m_device.close();
  emit adapterAbsentChanged( false );
  start();
}

void BluetoothAdapterWatch::noteAdapterAbsent()
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no Bluetooth adapter on this machine -- asked again every" << m_absentPollMsecs / 1000 << "s";
  m_isAdapterAbsent = true;
  emit adapterAbsentChanged( true );
  if( m_isPowered )
  {
    m_isPowered = false;
    emit poweredChanged( false );
  }
  emit poweredRead( false );
  reconsiderPoll();
}

void BluetoothAdapterWatch::reconsiderPoll()
{
  if( m_isAdapterAbsent )
  {
    if( !mp_pollTimer->isActive() )
      mp_pollTimer->start( m_absentPollMsecs );
    return;
  }
  const bool polls = m_isStarted && m_device.isValid() && ( !m_isPowered || m_hasSearchProblem );
  if( polls && !mp_pollTimer->isActive() )
    mp_pollTimer->start( m_pollMsecs );
  else if( !polls )
    mp_pollTimer->stop();
}
