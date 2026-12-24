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

#ifndef MM_BLUETOOTHDEFAULTS_H
#define MM_BLUETOOTHDEFAULTS_H

#include "BluetoothRecognisedBy.h"

#include <QBluetoothUuid>
#include <QByteArray>

/**
 * @namespace BluetoothDefaults
 * @brief Well-known GATT identifiers shared across BluetoothAdvertiser, BluetoothDiscoverer and BluetoothManager, and what Bluetooth is by default on this platform.
 *
 * Mirrors NetworkDefaults.h's own rationale: these three UUIDs are
 * genuinely public and need to be agreed on by name across several
 * classes, which is what earns them their own small, narrowly-scoped
 * header instead of a catch-all constants file. c_serviceUuid identifies
 * "this is a BeeBEEP peer" during BLE advertising/scanning -- the real
 * Hello/Identity handshake, and every field it carries, travels only after
 * a GATT link is established, never inside the advertisement itself.
 */
namespace BluetoothDefaults
{

/** @brief Custom GATT service UUID identifying a BeeBEEP peer, advertised by BluetoothAdvertiser and scanned for by BluetoothDiscoverer. */
inline const QBluetoothUuid c_serviceUuid{ QStringLiteral( "70e1b941-836c-4cae-b0bc-8481dddb67cc" ) };

/** @brief Write characteristic a central uses to send framed bytes to this device acting as peripheral. */
inline const QBluetoothUuid c_writeCharacteristicUuid{ QStringLiteral( "a429194d-6577-421a-aaf8-30f5dcb4b227" ) };

/** @brief Notify characteristic this device, acting as peripheral, uses to send framed bytes back to a subscribed central. */
inline const QBluetoothUuid c_notifyCharacteristicUuid{ QStringLiteral( "8026fcf8-67f8-41ad-97a0-f5876ed2651b" ) };

/** @brief Read characteristic holding this device's presence: one Tagged envelope, the same for every reader, set by BluetoothPeripheralBackendInterface::setPresence(). */
inline const QBluetoothUuid c_presenceCharacteristicUuid{ QStringLiteral( "c16ee56a-a7ee-44e0-95e3-fe201b5c4146" ) };

/** @brief Write characteristic a central uses to send mesh frames (BluetoothMeshFraming's chunks) to this device acting as peripheral. */
inline const QBluetoothUuid c_meshWriteCharacteristicUuid{ QStringLiteral( "810f0470-a322-44be-b9fd-da7171604df4" ) };

/** @brief Notify characteristic this device, acting as peripheral, uses to send mesh frames back to a subscribed central. */
inline const QBluetoothUuid c_meshNotifyCharacteristicUuid{ QStringLiteral( "1e8358c1-2a18-44c8-8613-20d9714879a2" ) };

/** @brief The ATT MTU every link starts with, before any exchange: 20 bytes a write. */
inline constexpr int c_defaultAttMtu = 23;

/**
 * @brief The longest value one GATT write or notification may carry, whatever the MTU: the ATT maximum attribute value length.
 *
 * **Deliberately a cap below the MTU's own room**: the largest MTU, 517,
 * leaves 514 bytes, but Android's `BluetoothGatt.writeCharacteristic()`
 * throws on a value over 512 (in Qt's Java handler thread, which does not
 * catch it: the process dies), and iOS caps a write at 512 too.
 */
inline constexpr int c_maxAttributeValueLength = 512;

/**
 * @brief The longest value this side writes or notifies: 508, four below what it declares and accepts (c_maxAttributeValueLength).
 *
 * **Deliberately below 512**: BlueZ's GATT server before 5.69 measures a
 * write's value with the 2-byte attribute handle still in it, so it refuses
 * a Write Request over 510 bytes (ATT 0x0d, Invalid Attribute Value Length)
 * and drops a Write Command over 510 without a word; a prepared (long) write
 * counts its 4 header bytes the same way and stops at 508. 508 passes both
 * paths on every BlueZ and every other stack, for 0.8% of the throughput.
 * The receiving side still declares and takes 512.
 */
inline constexpr int c_maxWrittenValueLength = 508;

/**
 * @brief The bytes one GATT write or notification carries on a link of att_mtu: the MTU less the 3-byte ATT header, at most c_maxWrittenValueLength.
 *
 * **An MTU below the default reads as the default**: Qt reports -1 where
 * the platform does not expose it (BlueZ), and every link carries 20.
 */
[[nodiscard]] inline constexpr int chunkSizeForMtu( int att_mtu ) noexcept
{
  const int room = ( att_mtu < c_defaultAttMtu ? c_defaultAttMtu : att_mtu ) - 3;
  return room < c_maxWrittenValueLength ? room : c_maxWrittenValueLength;
}

/**
 * @brief How long a backend waits between BluetoothLinkInterface::close() and actually dropping the link.
 *
 * Long enough for a Bye written just before to leave the local queue (a
 * GATT write is asynchronous), short enough that a closed link does not
 * linger. Not a constant the peer must agree on, unlike the UUIDs above.
 */
inline constexpr int c_linkCloseDelayMs = 500;

/**
 * @brief Whether a Client Characteristic Configuration value written on a link switches its characteristic's notifications on.
 *
 * **Deliberately the notification bit, never the exact 0x0001**: an Apple
 * peripheral reports every subscription as 0x0003, notifications and
 * indications both, since CoreBluetooth does not say which one the central
 * asked for. A value with the bit clear (an unsubscribe) is none.
 */
[[nodiscard]] inline bool isNotificationSubscription( const QByteArray& client_configuration_value ) noexcept
{
  return !client_configuration_value.isEmpty() && ( static_cast<quint8>( client_configuration_value.at( 0 ) ) & 0x01 ) != 0;
}

/**
 * @brief Whether this platform's peripheral sends a scan response of its own beside the advertisement -- what BluetoothAdvertiser is built with.
 *
 * **Deliberately false on Linux**: Qt's BlueZ backend has no separate scan
 * response and merges it into the one advertisement, where the beacon id's
 * 128-bit UUID beside the service's no longer fits a legacy advertisement's
 * 31 bytes: a legacy-only adapter refuses it, and one that can goes
 * extended, which a phone's default scan never hears. A device advertising
 * no beacon id is read by its address instead.
 */
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
inline constexpr bool c_platformSendsScanResponse = false;
#else
inline constexpr bool c_platformSendsScanResponse = true;
#endif

/**
 * @brief Whether this platform's peripheral lets its notifications out by the clock (BluetoothNotifyPacer).
 *
 * **Deliberately Android alone**: it refuses a notification that finds its
 * queue full, and Qt's Android backend keeps the refusal to itself. Apple's
 * and BlueZ's keep what they are given until the radio takes it, so a pace
 * there would only be slower.
 */
#if defined( Q_OS_ANDROID )
inline constexpr bool c_platformPacesNotifications = true;
#else
inline constexpr bool c_platformPacesNotifications = false;
#endif

#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
inline constexpr bool c_onPhoneOrTablet = true;
#else
inline constexpr bool c_onPhoneOrTablet = false;
#endif

/**
 * @brief `[Network] BluetoothAlwaysOn` until the person chooses: on a phone or a tablet, off on a desktop.
 *
 * **The one place that decides it**, with c_isExperimental: Core's default
 * and the interface's "Experimental" tag beside the option read these two,
 * never a platform test of their own. **Deliberately off on a desktop**:
 * Bluetooth there is a product not yet released -- an option a person turns
 * on, said to be experimental -- while on a phone it is how colleagues
 * around are reached with no network in common, and stays on until
 * switched off.
 */
inline constexpr bool c_alwaysOnByDefault = c_onPhoneOrTablet;

/** @brief Whether the Bluetooth option is shown as experimental: on a desktop only. */
inline constexpr bool c_isExperimental = !c_onPhoneOrTablet;

/**
 * @brief `[Privacy] RecogniseMeOverBluetooth` until the person chooses, on a phone or a tablet and on a desktop.
 *
 * **Everyone where Bluetooth is on from the start**: people around meet with
 * no network in common and one of them searching. A desktop, where Bluetooth
 * is an option turned on for one's own contacts, stays with those. A
 * function, so that both answers are tested on any platform.
 */
[[nodiscard]] inline constexpr BluetoothRecognisedBy recognisedByDefaultFor( bool on_phone_or_tablet ) noexcept
{
  return on_phone_or_tablet ? BluetoothRecognisedBy::Everyone : BluetoothRecognisedBy::Contacts;
}

/** @brief recognisedByDefaultFor() this device: read by Core and by the interface's "default" mark. */
inline constexpr BluetoothRecognisedBy c_recognisedByDefault = recognisedByDefaultFor( c_onPhoneOrTablet );

} // namespace BluetoothDefaults

#endif // MM_BLUETOOTHDEFAULTS_H
