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

#include "BluetoothGattWriter.h"

#include "BluetoothDefaults.h"
#include "BluetoothGattWriteQueue.h"
#include "Log.h"

#include <QLowEnergyCharacteristic>
#include <QLowEnergyDescriptor>

bool BluetoothGattWriter::fitsOneWrite( const QByteArray& value ) noexcept
{
  return value.size() <= BluetoothDefaults::c_maxAttributeValueLength;
}

bool BluetoothGattWriter::writeCharacteristic( QLowEnergyService& service, const QLowEnergyCharacteristic& characteristic, const QByteArray& value,
                                               QLowEnergyService::WriteMode mode, const QString& who )
{
  if( !fitsOneWrite( value ) )
  {
    qCWarning( lcNetwork ) << qPrintable( who ) << "refuses a GATT write of" << value.size() << "bytes into" << characteristic.uuid().toString()
                           << "-- over the" << BluetoothDefaults::c_maxAttributeValueLength << "a value may hold";
    return false;
  }

  service.writeCharacteristic( characteristic, value, mode );
  return true;
}

bool BluetoothGattWriter::writeCharacteristic( BluetoothGattWriteQueue& queue, const QBluetoothUuid& characteristic, const QByteArray& value, const QString& who )
{
  if( !fitsOneWrite( value ) )
  {
    qCWarning( lcNetwork ) << qPrintable( who ) << "refuses a GATT write of" << value.size() << "bytes into" << characteristic.toString()
                           << "-- over the" << BluetoothDefaults::c_maxAttributeValueLength << "a value may hold";
    return false;
  }

  queue.enqueue( characteristic, value );
  return true;
}

bool BluetoothGattWriter::writeDescriptor( QLowEnergyService& service, const QLowEnergyDescriptor& descriptor, const QByteArray& value, const QString& who )
{
  if( !fitsOneWrite( value ) )
  {
    qCWarning( lcNetwork ) << qPrintable( who ) << "refuses a GATT descriptor write of" << value.size() << "bytes into" << descriptor.uuid().toString()
                           << "-- over the" << BluetoothDefaults::c_maxAttributeValueLength << "a value may hold";
    return false;
  }

  service.writeDescriptor( descriptor, value );
  return true;
}

void BluetoothGattWriter::watchWriteErrors( QLowEnergyService& service, QObject& context, const std::function<void()>& on_lost, const QString& who )
{
  QObject::connect( &service, &QLowEnergyService::errorOccurred, &context, [ &service, on_lost, who ]( QLowEnergyService::ServiceError error )
  {
    if( error != QLowEnergyService::CharacteristicWriteError )
      return;
    qCWarning( lcNetwork ) << qPrintable( who ) << "a GATT write into service" << service.serviceUuid().toString()
                           << "was refused after it was queued -- the stack dropped it (Qt says no characteristic)";
    on_lost();
  } );
}

