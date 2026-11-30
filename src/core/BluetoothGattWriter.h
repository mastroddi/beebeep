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

#ifndef MM_BLUETOOTHGATTWRITER_H
#define MM_BLUETOOTHGATTWRITER_H

#include <QByteArray>
#include <QLowEnergyService>
#include <QString>

#include <functional>

class BluetoothGattWriteQueue;
class QBluetoothUuid;
class QLowEnergyCharacteristic;
class QLowEnergyDescriptor;

/**
 * @class BluetoothGattWriter
 * @brief The one place a value leaves for GATT: every characteristic and descriptor write of BluetoothDiscoverer and BluetoothAdvertiser goes through it.
 *
 * It checks the value against BluetoothDefaults::c_maxAttributeValueLength,
 * logs a refusal, and only then hands the value to Qt.
 *
 * **Deliberately one function for every write**: a rule every write must
 * keep lives here once, and a write that misbehaves on a platform is
 * found, logged and fixed in one place.
 *
 * **Deliberately refusing a value over 512 bytes**, though no caller sizes
 * one (BluetoothDefaults::chunkSizeForMtu() caps the chunks): Android's
 * `BluetoothGatt.writeCharacteristic()` throws on it inside Qt's Java
 * handler thread, which catches nothing, and the process dies. A refused
 * write is only a failed one.
 */
class BluetoothGattWriter
{
public:
  BluetoothGattWriter() = delete;

  /** @brief True when value fits one GATT write: at most BluetoothDefaults::c_maxAttributeValueLength bytes. */
  [[nodiscard]] static bool fitsOneWrite( const QByteArray& value ) noexcept;

  /**
   * @brief Writes value into characteristic of service (a remote one as a central, a local one as a peripheral: a notification).
   * @param service The service written through; a remote one as a central, a local one as a peripheral.
   * @param characteristic Belongs to service.
   * @param value At most BluetoothDefaults::c_maxAttributeValueLength bytes; a longer one is refused.
   * @param mode With or without response; ignored for a notification.
   * @param who Who writes, for the log: the caller's objectName() or the link's device.
   * @return False, with a warning, when value does not fit one write; true once Qt has it.
   */
  static bool writeCharacteristic( QLowEnergyService& service, const QLowEnergyCharacteristic& characteristic, const QByteArray& value,
                                   QLowEnergyService::WriteMode mode, const QString& who );

  /** @brief Queues value as a write with response into characteristic, under the same rule: what a central's link writes. */
  static bool writeCharacteristic( BluetoothGattWriteQueue& queue, const QBluetoothUuid& characteristic, const QByteArray& value, const QString& who );

  /** @brief Writes value into descriptor of service, under the same rule as writeCharacteristic(). */
  static bool writeDescriptor( QLowEnergyService& service, const QLowEnergyDescriptor& descriptor, const QByteArray& value, const QString& who );

  /**
   * @brief Reports, with a warning, every characteristic write of service the stack refused after Qt had queued it.
   *
   * **Deliberately the one place a lost write is seen**: Qt reports a
   * failed characteristic write only as `QLowEnergyService::errorOccurred(
   * CharacteristicWriteError )` -- no characteristic, no handle. What the
   * loss means for the link is the caller's observer's to decide.
   * @param service The service watched; the watch ends with it.
   * @param context Ends the watch when destroyed.
   * @param on_lost Called once per write lost.
   * @param who Who writes, for the log: the link's device or the caller's objectName().
   */
  static void watchWriteErrors( QLowEnergyService& service, QObject& context, const std::function<void()>& on_lost, const QString& who );
};

#endif // MM_BLUETOOTHGATTWRITER_H
