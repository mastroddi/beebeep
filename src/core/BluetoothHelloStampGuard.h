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



#ifndef MM_BLUETOOTHHELLOSTAMPGUARD_H
#define MM_BLUETOOTHHELLOSTAMPGUARD_H

#include <QByteArray>
#include <QHash>

/**
 * @class BluetoothHelloStampGuard
 * @brief Which static keys an IK handshake is answered from, and the greatest stamp each one's message 1 carried: a replayed message 1 is not answered.
 *
 * Noise IK's first message has no replay protection: whoever sniffed one
 * genuine dial could replay it at any device, any day, and only the device
 * it was sealed to would answer -- a permanent "are you this device?"
 * detector. So an IK dialer stamps its message 1 with a monotonic counter
 * (BluetoothHelloPayload::stamp()), and this guard answers a key only with
 * a stamp greater than its record.
 *
 * **Deliberately recorded when message 1 opens, not when the handshake
 * completes**: the payload is encrypted after the static-static agreement,
 * so a message 1 that opened from a key is that key's holder's own, unless
 * this device's static key is stolen. A handshake an attacker jams after
 * message 1 then still burns the stamp, and leaves no replayable token
 * behind. The accepted cost: a thief of this device's static key can forge
 * message 1s with high stamps and keep a contact from reaching it by IK,
 * when far worse is already open to it.
 *
 * Pure: the records come from the owner (persisted beside the pinned key),
 * and admit() raises one at once, for the owner to persist it.
 */
class BluetoothHelloStampGuard
{
public:
  BluetoothHelloStampGuard() = default;

  /**
   * @brief Replaces the keys answered, each with the greatest stamp persisted for it.
   *
   * **A record never goes down here**: a key already known keeps the
   * greater of its two records, since the owner's copy may lag one just
   * admitted.
   */
  void setAnswerable( const QHash<QByteArray, quint64>& records );

  /**
   * @brief Whether a message 1 that opened from static_key with stamp is answered; true raises the key's record to stamp.
   * @return False for a key not answered, or a stamp not greater than the record (0, no stamp, never is).
   */
  [[nodiscard]] bool admit( const QByteArray& static_key, quint64 stamp );

  /** @brief Whether static_key is answered at all. */
  [[nodiscard]] inline bool isAnswerable( const QByteArray& static_key ) const noexcept;

  /** @brief The greatest stamp admitted or persisted for static_key; 0 for none or a key not answered. */
  [[nodiscard]] inline quint64 record( const QByteArray& static_key ) const noexcept;

private:
  QHash<QByteArray, quint64> m_records;
};

// Inline Functions
inline bool BluetoothHelloStampGuard::isAnswerable( const QByteArray& static_key ) const noexcept { return m_records.contains( static_key ); }
inline quint64 BluetoothHelloStampGuard::record( const QByteArray& static_key ) const noexcept { return m_records.value( static_key, 0 ); }

#endif // MM_BLUETOOTHHELLOSTAMPGUARD_H
