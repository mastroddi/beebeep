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

#ifndef MM_BLUETOOTHGATTSERVICEINTERFACE_H
#define MM_BLUETOOTHGATTSERVICEINTERFACE_H

#include <QBluetoothUuid>
#include <QByteArray>

/**
 * @class BluetoothGattServiceInterface
 * @brief What BluetoothGattWriteQueue writes into: a remote GATT service's characteristics, by uuid.
 *
 * **Deliberately a seam of its own**: QLowEnergyService has no virtuals and
 * cannot be made outside a connected controller, so the queue writes through
 * this interface -- BluetoothGattService over Qt's, a fake in the tests --
 * and is told of confirmations and failures by whoever owns it.
 */
class BluetoothGattServiceInterface
{
public:
  virtual ~BluetoothGattServiceInterface() = default;

  /** @brief Hands value to the stack as a write into the characteristic called characteristic, with response or without; a response's outcome comes later. */
  virtual void write( const QBluetoothUuid& characteristic, const QByteArray& value, bool with_response ) = 0;
};

#endif // MM_BLUETOOTHGATTSERVICEINTERFACE_H
