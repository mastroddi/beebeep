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

#ifndef MM_BLUEZMTUSOURCE_H
#define MM_BLUEZMTUSOURCE_H

#include "BluetoothMtuSourceInterface.h"

#include <QBluetoothUuid>
#include <QMap>
#include <QVariantMap>

/**
 * @class BlueZMtuSource
 * @brief BluetoothMtuSourceInterface on Linux: BlueZ's own MTU of a link, read over D-Bus from the peer's characteristic.
 *
 * BlueZ (5.62 on) carries the link's negotiated MTU as the "MTU" property
 * of each org.bluez.GattCharacteristic1 under the device; one
 * ObjectManager.GetManagedObjects call finds the device by its address
 * and reads it from the write characteristic. **Deliberately
 * asynchronous**: the bus is never waited on from the thread that runs the
 * links. Anywhere but Linux, and on a BlueZ without the property or a
 * failed call, the answer is -1 and the link keeps Qt's value.
 */
class BlueZMtuSource : public BluetoothMtuSourceInterface
{
public:
  /** @brief Interfaces by name, then properties by name, of one object: GetManagedObjects' value for one path. */
  using Interfaces = QMap<QString, QVariantMap>;
  /** @brief GetManagedObjects' answer, its object paths as text. */
  using ManagedObjects = QMap<QString, Interfaces>;

  /** @param characteristic_uuid The characteristic whose MTU is read: one this side writes, so it is always there. */
  explicit BlueZMtuSource( const QBluetoothUuid& characteristic_uuid );

  void requestMtu( const QString& device_key, QObject* context, std::function<void( int )> done ) override;

  /**
   * @brief The MTU BlueZ records for the link to the device at address, read from its characteristic_uuid; -1 when there is none.
   *
   * **The path decides who owns a characteristic**: BlueZ places a
   * device's services and characteristics under the device's own object
   * path, so a characteristic of another device is never taken for it.
   */
  [[nodiscard]] static int mtuOf( const ManagedObjects& objects, const QString& address, const QBluetoothUuid& characteristic_uuid );

private:
  QBluetoothUuid m_characteristicUuid;
};

#endif // MM_BLUEZMTUSOURCE_H
