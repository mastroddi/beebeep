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
#ifndef MM_LINKCONFIRMATIONKEY_H
#define MM_LINKCONFIRMATIONKEY_H

#include <QByteArray>

/**
 * @class LinkConfirmationKey
 * @brief The key a link's Identity proof is made with, from a finished Noise handshake: the same derivation on TCP and Bluetooth.
 *
 *     key = HKDF-SHA256( ikm = initiator-to-responder key || responder-to-initiator key,
 *                        info = label (with its NUL) || handshake hash, 32 bytes )
 *
 * Both direction keys and the handshake hash bind it to this one handshake;
 * the label tells the transports apart. **Deliberately apart from the frame
 * keys**: the proof is checked on a link whose frames may be unencrypted in
 * a Debug build, so it needs a key of its own.
 */
class LinkConfirmationKey
{
public:
  LinkConfirmationKey() = delete;

  /** @brief A key's size, and the derived key's. */
  static constexpr qsizetype c_keySize = 32;

  /**
   * @brief Derives the key; out is empty on a failure.
   * @param label The transport's label; its terminating NUL is part of the info.
   * @param initiator_to_responder Split()'s first key.
   * @param responder_to_initiator Split()'s second key.
   * @param handshake_hash The handshake hash h, once complete.
   * @param out Replaced by the derived key, c_keySize bytes; empty on a failure.
   * @return False when HKDF fails.
   */
  [[nodiscard]] static bool derive( const char* label, const QByteArray& initiator_to_responder, const QByteArray& responder_to_initiator,
                                    const QByteArray& handshake_hash, QByteArray& out );
};

#endif // MM_LINKCONFIRMATIONKEY_H
