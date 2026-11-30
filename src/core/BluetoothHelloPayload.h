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


#ifndef MM_BLUETOOTHHELLOPAYLOAD_H
#define MM_BLUETOOTHHELLOPAYLOAD_H

#include "HelloPayload.h"

#include <QByteArray>

/**
 * @class BluetoothHelloPayload
 * @brief What a Bluetooth handshake says beside its keys: the encryption and compression wishes, the run id and an IK dialer's stamp, carried inside a Noise payload.
 *
 *     version 1 | flags 1 | run id (QByteArray) | stamp 8 (version 2)
 *
 * **The stamp**: Noise IK's first message has no replay protection, and its
 * answer would tell whoever replays a sniffed one which device it is. An IK
 * dialer stamps message 1 with a monotonic 64-bit value of its own, which
 * only grows across its restarts; the acceptor answers only a stamp greater
 * than the last one this dialer proved. No clock is agreed: only the
 * dialer's own counter grows. 0 is no stamp (XX, or a first version), and a
 * stamp of 0 is never greater than any record.
 *
 * The flags are HelloPayload's own bits for the four wishes. Inside Noise,
 * the payload is encrypted wherever the pattern has a key and bound to the
 * handshake hash everywhere, so nobody in between changes it. **No
 * opensHandshake**: the handshake frame's message index says who opened.
 * **No listen port or link id**: a Bluetooth link has neither.
 *
 * Grows by the rules of every payload: fields appended, the version
 * bumped, a reader taking what it knows and ignoring the rest.
 */
class BluetoothHelloPayload
{
public:
  /** @brief The format this build writes. */
  static constexpr quint8 c_version = 2;

  BluetoothHelloPayload() = default;

  /** @brief The payload of intent: its four wishes and its run id. */
  explicit BluetoothHelloPayload( const HelloIntent& intent, quint64 stamp = 0 );

  /** @brief The intent it carries, opensHandshake, listenPort and linkId left at their defaults. */
  [[nodiscard]] inline const HelloIntent& intent() const noexcept;

  /** @brief An IK dialer's stamp: monotonic across its restarts; 0 for none. */
  [[nodiscard]] inline quint64 stamp() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload written by this or a later build.
   * @param bytes The payload (untrusted, though authenticated by the handshake).
   * @param ok False for a truncated stream or a version 0.
   */
  [[nodiscard]] static BluetoothHelloPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  HelloIntent m_intent;
  quint64 m_stamp{ 0 };
};

// Inline Functions
inline const HelloIntent& BluetoothHelloPayload::intent() const noexcept { return m_intent; }
inline quint64 BluetoothHelloPayload::stamp() const noexcept { return m_stamp; }

#endif // MM_BLUETOOTHHELLOPAYLOAD_H
