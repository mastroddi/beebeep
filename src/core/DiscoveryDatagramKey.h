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


#ifndef MM_DISCOVERYDATAGRAMKEY_H
#define MM_DISCOVERYDATAGRAMKEY_H

#include "AesGcm.h"

#include <QByteArray>

class NetworkPasswordKeys;

/**
 * @class DiscoveryDatagramKey
 * @brief The key that seals the discovery datagrams under a network password.
 *
 * Invalid (default-constructed) means no password: the datagrams go in
 * clear. Valid, every datagram is AES-256-GCM under **a key of its own**,
 * drawn with its nonce from one HKDF over this key and a random 16-byte salt
 * the datagram carries in front; the clear header and the salt are the
 * additional data: 32 bytes of overhead.
 * A datagram that does not authenticate is dropped without a word, so two
 * groups under different passwords on one LAN do not see each other.
 *
 * **The key is NetworkPasswordKeys::datagramKey()**: one PBKDF2 per start
 * of the network thread, with a fixed salt -- the same slow step that
 * makes the Hello's key, so a captured datagram is never a cheaper door
 * than a captured Hello, and no receiver ever derives per datagram (a
 * salt carried in the datagram would let a hostile node choose how much
 * work every other one does). That class's comment holds the derivation.
 *
 * **A key per datagram, as the Hello has one per frame**: the network's key
 * is the whole group's, and one key with random 96-bit nonces is safe only
 * to about 2^32 datagrams -- a thousand nodes renewing every 30 s reach that
 * in about four years of one password. Under a fresh key and nonce for each
 * salt, a repeat needs two equal 128-bit salts. Not the Announce counter
 * either: it is unique only per sender. The cost: 4 bytes a datagram and one
 * HKDF per datagram sealed or heard -- cheap, and the slow step (the
 * password's) is still done once per start, never per datagram.
 *
 * **Who holds the key, and for how long**: the bytes are shared with the
 * NetworkPasswordKeys they came from and with every copy, for one start of
 * the network thread (PresenceAnnouncer keeps one); the last holder to go
 * wipes them.
 */
class DiscoveryDatagramKey
{
public:
  /** The random salt each sealed datagram carries in front: its key and nonce are drawn from it. */
  static constexpr int c_saltSize = 16;
  /** Salt and tag: what a sealed datagram adds. */
  static constexpr int c_overhead = c_saltSize + AesGcm::c_tagSize;

  /** @brief Constructs the "no password" key: isValid() is false. */
  DiscoveryDatagramKey() = default;
  ~DiscoveryDatagramKey();

  DiscoveryDatagramKey( const DiscoveryDatagramKey& ) = default;
  /** @brief Takes other's key, wiping this one's first when it held the last copy. */
  DiscoveryDatagramKey& operator=( const DiscoveryDatagramKey& other );

  /** @brief Constructs the datagram key of @p keys; invalid when they are. */
  explicit DiscoveryDatagramKey( const NetworkPasswordKeys& keys );

  [[nodiscard]] inline bool isValid() const noexcept;

  /**
   * @brief Seals plaintext, authenticating aad with it.
   * @return salt || ciphertext || tag; empty for an invalid key or a cipher failure.
   */
  [[nodiscard]] QByteArray seal( const QByteArray& aad, const QByteArray& plaintext ) const;

  /**
   * @brief Opens what seal() produced under the same key and aad.
   * @param aad The additional authenticated data seal() was given; any other fails authentication.
   * @param sealed What seal() returned (untrusted: a datagram's bytes).
   * @param out_plaintext Set on success only.
   * @return False for an invalid key, a short input, or a failed authentication (another password, a tampered byte). Silent: peer data.
   */
  [[nodiscard]] bool open( const QByteArray& aad, const QByteArray& sealed, QByteArray& out_plaintext ) const;

private:
  /** Cleanses the key bytes when this is their last holder; a shared copy is left to the last one. */
  void wipe() noexcept;

  QByteArray m_key;
};

// Inline Functions
inline bool DiscoveryDatagramKey::isValid() const noexcept { return !m_key.isEmpty(); }

#endif // MM_DISCOVERYDATAGRAMKEY_H
