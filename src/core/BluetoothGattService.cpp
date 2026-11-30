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

#include "BluetoothGattService.h"

#include "BluetoothGattWriteQueue.h"
#include "BluetoothGattWriter.h"

#include <QLowEnergyCharacteristic>
#include <QLowEnergyService>

BluetoothGattService::BluetoothGattService( QLowEnergyService& service, const QString& who )
  : QObject( &service )
  , m_service( service )
  , m_who( who )
{
  setObjectName( "BluetoothGattService" );
}

void BluetoothGattService::write( const QBluetoothUuid& characteristic, const QByteArray& value, bool with_response )
{
  static_cast<void>( BluetoothGattWriter::writeCharacteristic( m_service, m_service.characteristic( characteristic ), value,
                                                               with_response ? QLowEnergyService::WriteWithResponse : QLowEnergyService::WriteWithoutResponse,
                                                               m_who ) );
}

void BluetoothGattService::report( BluetoothGattWriteQueue& queue )
{
  connect( &m_service, &QLowEnergyService::characteristicWritten, &queue, [ &queue ]( const QLowEnergyCharacteristic& characteristic, const QByteArray& )
  {
    queue.onWritten( characteristic.uuid() );
  } );
  BluetoothGattWriter::watchWriteErrors( m_service, queue, [ &queue ]() { queue.onWriteFailed(); }, m_who );
}
