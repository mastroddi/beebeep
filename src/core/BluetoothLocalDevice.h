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


#ifndef MM_BLUETOOTHLOCALDEVICE_H
#define MM_BLUETOOTHLOCALDEVICE_H

#include "BluetoothLocalDeviceInterface.h"

#include <QObject>

/**
 * @class BluetoothLocalDevice
 * @brief The real BluetoothLocalDeviceInterface: Qt's QBluetoothLocalDevice, the only place in BeeBEEP that opens one.
 *
 * **Deliberately made in start(), not in the constructor**: this object is
 * built on one thread and moved to the Bluetooth thread, and on Android the
 * local device's private part is a QObject outside the parent chain, which
 * the move leaves behind. Made there, it lives where it is read.
 */
class BluetoothLocalDevice : public QObject, public BluetoothLocalDeviceInterface
{
  Q_OBJECT

public:
  explicit BluetoothLocalDevice( QObject* parent = nullptr );

  /** @brief QCoreApplication::checkPermission() for QBluetoothPermission: never a prompt; Linux and Windows are always granted. */
  [[nodiscard]] bool isPermitted() const override;
  void start( std::function<void( QBluetoothLocalDevice::HostMode )> on_host_mode ) override;
  [[nodiscard]] bool isValid() const override;
  [[nodiscard]] QBluetoothLocalDevice::HostMode hostMode() const override;
  [[nodiscard]] bool hasAdapter() const override;
  void close() override;

private:
  QBluetoothLocalDevice* mp_device = nullptr;
};

#endif // MM_BLUETOOTHLOCALDEVICE_H
