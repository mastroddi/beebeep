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


#ifndef MM_LINKSTATICKEYINTERFACE_H
#define MM_LINKSTATICKEYINTERFACE_H

#include <QByteArray>

/**
 * @class LinkStaticKeyInterface
 * @brief This installation's static X25519 key as a link's handshake uses it: the public half, and a raw Diffie-Hellman with the private half.
 *
 * **Deliberately no access to the private key**: the handshake
 * (ConnectionSocketKeyExchange::generateSessionKey()) needs two Diffie-
 * Hellmans with it and nothing else, so the private bytes stay inside the
 * one object that already holds them (E2EIdentityKeyExchange, through
 * E2ELinkStaticKey) and are never copied into a socket or its config.
 *
 * **Immutable and thread-safe by contract**: one instance serves every
 * socket of the network and Bluetooth threads for the process's life, with
 * no lock; an implementation only reads what it was constructed with.
 */
class LinkStaticKeyInterface
{
public:
  /** @brief The size of a raw X25519 public key, the only size a Hello's static key may have. */
  static constexpr int c_publicKeySize = 32;

  virtual ~LinkStaticKeyInterface() = default;

  /**
   * @brief Returns the raw 32-byte X25519 public key this installation announces in its Hello.
   */
  [[nodiscard]] virtual QByteArray publicKey() const = 0;

  /**
   * @brief Computes the raw, unhashed X25519 output of the static private key with @p peer_public_key.
   * @param peer_public_key The peer's raw 32-byte X25519 public key (ephemeral or static).
   * @param out_raw_secret Filled with the 32 raw bytes on success; left untouched on failure.
   * @return True on success.
   */
  [[nodiscard]] virtual bool computeRawSecret( const QByteArray& peer_public_key, QByteArray& out_raw_secret ) const = 0;
};

#endif // MM_LINKSTATICKEYINTERFACE_H
