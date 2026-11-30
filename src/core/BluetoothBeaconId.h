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


#ifndef MM_BLUETOOTHBEACONID_H
#define MM_BLUETOOTHBEACONID_H

#include <QBluetoothUuid>
#include <QByteArray>
#include <QList>

#include <array>

/**
 * @namespace BluetoothBeaconId
 * @brief The beacon id on the air: 16 bytes, mostly random, riding as a second 128-bit service UUID in the scan response.
 *
 * The advertisement names the BeeBEEP service; the beacon id, meaningless
 * to anybody until a Tagged presence binds it, is the scan response's
 * service UUID. A scanner reads it back among the device's service UUIDs.
 * New at every rotation, with the advertisement restarted, so the address
 * and the beacon id change together.
 *
 * **Deliberately marked, 22 of its 128 bits fixed**: a scanner cannot tell
 * which of a device's service UUIDs came in the scan response -- BlueZ
 * lists every one advertised and, after a connection, those of the GATT
 * table too (a Samsung phone's own) -- so a beacon id says it is one. It
 * is an RFC 9562 version 8 UUID (custom, the RFC variant) whose first two
 * bytes are c_tag: a foreign UUID passes for one by chance once in about
 * four million. The 106 bits left are random: nothing ties a rotation to
 * the next, and the mark tells a stranger nothing the BeeBEEP service
 * beside it does not.
 */
namespace BluetoothBeaconId
{

/** @brief The size of a beacon id. */
inline constexpr qsizetype c_size = 16;

/** @brief The first two bytes of every beacon id. */
inline constexpr std::array<quint8, 2> c_tag{ 0xbe, 0xeb };

/** @brief A new beacon id: marked, the rest from the system's cryptographic generator, so nothing about it ties one rotation to the next. */
[[nodiscard]] QByteArray fresh();

/** @brief Whether bytes is a beacon id: c_size bytes, c_tag first, version 8 and the RFC variant. */
[[nodiscard]] bool isMarked( const QByteArray& bytes ) noexcept;

/** @brief The service UUID that carries beacon_id; a null UUID for one that is not c_size bytes. */
[[nodiscard]] QBluetoothUuid toServiceUuid( const QByteArray& beacon_id );

/** @brief The beacon id among a device's service UUIDs: the one marked (isMarked()); empty when there is none, or more than one -- a guess would be a wrong lookup. */
[[nodiscard]] QByteArray fromServiceUuids( const QList<QBluetoothUuid>& service_uuids );

} // namespace BluetoothBeaconId

#endif // MM_BLUETOOTHBEACONID_H
