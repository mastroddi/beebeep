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


#include "BluetoothLocalDevice.h"

#include "Log.h"

#include <QCoreApplication>
#include <QPermission>

BluetoothLocalDevice::BluetoothLocalDevice( QObject* parent )
  : QObject( parent )
{
  setObjectName( "BluetoothLocalDevice" );
}

bool BluetoothLocalDevice::isPermitted() const
{
  return QCoreApplication::instance() && QCoreApplication::instance()->checkPermission( QBluetoothPermission() ) == Qt::PermissionStatus::Granted;
}

void BluetoothLocalDevice::start( std::function<void( QBluetoothLocalDevice::HostMode )> on_host_mode )
{
  if( mp_device )
    return;
  mp_device = new QBluetoothLocalDevice( this );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "watching the adapter" << mp_device->address().toString() << "-- valid:" << mp_device->isValid();
  connect( mp_device, &QBluetoothLocalDevice::hostModeStateChanged, this, [ on_host_mode = std::move( on_host_mode ) ]( QBluetoothLocalDevice::HostMode mode )
  {
    on_host_mode( mode );
  } );
}

bool BluetoothLocalDevice::isValid() const
{
  return mp_device && mp_device->isValid();
}

QBluetoothLocalDevice::HostMode BluetoothLocalDevice::hostMode() const
{
  return mp_device ? mp_device->hostMode() : QBluetoothLocalDevice::HostPoweredOff;
}

bool BluetoothLocalDevice::hasAdapter() const
{
  // **Deliberately only on desktop Linux**, where the answer is proved: a wrong
  // "none" elsewhere would keep a working adapter off the air for good.
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  return !QBluetoothLocalDevice::allDevices().isEmpty();
#else
  return true;
#endif
}

void BluetoothLocalDevice::close()
{
  delete mp_device;
  mp_device = nullptr;
}
