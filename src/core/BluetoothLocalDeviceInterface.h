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


#ifndef MM_BLUETOOTHLOCALDEVICEINTERFACE_H
#define MM_BLUETOOTHLOCALDEVICEINTERFACE_H

#include <QBluetoothLocalDevice>

#include <functional>

/**
 * @class BluetoothLocalDeviceInterface
 * @brief What BluetoothAdapterWatch reads: this machine's Bluetooth adapter, its host mode and its changes.
 *
 * **Deliberately a seam of its own**: QBluetoothLocalDevice has no virtuals
 * and talks to the real adapter, so the watch reads through this interface
 * -- BluetoothLocalDevice over Qt's, a fake in the tests.
 */
class BluetoothLocalDeviceInterface
{
public:
  virtual ~BluetoothLocalDeviceInterface() = default;

  /** @brief Whether the platform lets BeeBEEP use Bluetooth now (QBluetoothPermission granted), read without ever asking: false keeps the adapter unopened. */
  [[nodiscard]] virtual bool isPermitted() const = 0;

  /** @brief Opens the adapter on the calling thread; on_host_mode is then called with each host mode the platform reports. */
  virtual void start( std::function<void( QBluetoothLocalDevice::HostMode )> on_host_mode ) = 0;

  /** @brief Whether there is an adapter to watch: false before start(), with none, or where Qt has no local device (iOS). */
  [[nodiscard]] virtual bool isValid() const = 0;

  /** @brief The adapter's host mode, read now. */
  [[nodiscard]] virtual QBluetoothLocalDevice::HostMode hostMode() const = 0;

  /** @brief Whether this machine has a Bluetooth adapter now, asked afresh: true wherever the answer is not proved (all but desktop Linux). */
  [[nodiscard]] virtual bool hasAdapter() const = 0;

  /** @brief Lets go of what start() opened: the next start() opens the adapter there is then. */
  virtual void close() = 0;
};

#endif // MM_BLUETOOTHLOCALDEVICEINTERFACE_H
