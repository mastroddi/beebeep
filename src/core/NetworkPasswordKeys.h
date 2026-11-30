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


#ifndef MM_NETWORKPASSWORDKEYS_H
#define MM_NETWORKPASSWORDKEYS_H

#include "AesGcm.h"
#include "Argon2idFailure.h"

#include <QByteArray>

#include <functional>

/**
 * @class NetworkPasswordKeys
 * @brief The keys a network password gives: one for the discovery datagrams, one for the Hello.
 *
 * Invalid (default-constructed) means no password: datagrams and Hello
 * travel in clear. Valid, it holds two 32-byte keys, derived together:
 *
 *   master       = Argon2id( password, "beebeep-network-key-v2", t 3, m 64 MiB, p 4, 32 )
 *   datagram key = HKDF-SHA256( master, info "beebeep-discovery-key-v2\0", 32 )
 *   hello key    = HKDF-SHA256( master, info "beebeep-hello-key-v1\0", 32 )
 *
 * **One Argon2id, two labels -- wire constants**: every node of a group
 * must derive the same keys from the same password, so the salt, the
 * parameters and the labels never change (a new derivation is a new salt
 * string). The password is typed by a person, so the slow step is a
 * memory-hard one: each guess fills and walks 64 MiB, what a graphics card
 * cannot do by the million; the labels only separate the two uses, and a
 * captured datagram and a captured Hello cost a guesser the same Argon2id.
 * **The salt is fixed, not per installation**: a receiver must reach the
 * key before it knows anything about the sender, and a salt chosen by the
 * sender would let any node on the LAN choose how much work every other
 * one does. Its price, a guess list precomputed once for every BeeBEEP
 * group, is paid only by a weak password.
 *
 * **The master is derived once per password, not per start**: it costs
 * about 100 ms on a current laptop in Release, a third of a second in a
 * Debug build, more on a phone. deriveMasterKey() is the slow step, on a
 * transport thread, never the UI's; the master is then kept in the secret
 * store beside the password (NetworkPasswordStore::saveMasterKey()), which
 * already holds what it is derived from, and every later start takes the
 * two keys from it with fromMasterKey() -- two HKDFs. The two keys live
 * here and in the sealers built from them, for one start of the transport
 * thread; copies share the key bytes; the last one to go wipes them.
 */
class NetworkPasswordKeys
{
public:
  /** Bytes of each key: an AES-256 key. */
  static constexpr int c_keySize = AesGcm::c_keySize;

  /** @brief Constructs the "no password" keys: isValid() is false. */
  NetworkPasswordKeys() = default;
  ~NetworkPasswordKeys();

  NetworkPasswordKeys( const NetworkPasswordKeys& ) = default;
  /** @brief Takes other's keys, wiping this one's first when it held the last copy. */
  NetworkPasswordKeys& operator=( const NetworkPasswordKeys& other );

  /**
   * @brief Derives both keys of a network password.
   * @param password The password exactly as ConnectionSocketConfig::networkPassword holds it.
   * @param ok Set to whether the keys were derived, when not null.
   * @param failure Set to why they were not, when not null: Argon2id::Failure::OutOfMemory passes, anything else is Other.
   * @return The keys; invalid ones for an empty password or a failed derivation.
   */
  [[nodiscard]] static NetworkPasswordKeys fromPassword( const QByteArray& password, bool* ok = nullptr, Argon2id::Failure* failure = nullptr );

  /**
   * @brief The slow step alone: the master of a network password, c_keySize bytes, to keep in the secret store.
   * @param password The password exactly as ConnectionSocketConfig::networkPassword holds it.
   * @param failure Set to why no master came (Argon2id::Failure::None on success), when not null.
   * @return The master; empty for an empty password or a failed derivation. The caller cleanses it.
   */
  [[nodiscard]] static QByteArray deriveMasterKey( const QByteArray& password, Argon2id::Failure* failure = nullptr );

  /** @brief deriveMasterKey()'s shape: what a transport takes, so a test can make the slow step fail as the memory or the library would. */
  using MasterKeyDeriver = std::function<QByteArray( const QByteArray& password, Argon2id::Failure* failure )>;

  /**
   * @brief Both keys from a master deriveMasterKey() made: two HKDFs, no slow step.
   * @param master_key c_keySize bytes.
   * @param ok Set to whether the keys were derived, when not null.
   */
  [[nodiscard]] static NetworkPasswordKeys fromMasterKey( const QByteArray& master_key, bool* ok = nullptr );

  [[nodiscard]] inline bool isValid() const noexcept;

  /** @brief The discovery datagrams' key, c_keySize bytes; empty when invalid. */
  [[nodiscard]] inline const QByteArray& datagramKey() const noexcept;

  /** @brief The Hello's key, c_keySize bytes; empty when invalid. */
  [[nodiscard]] inline const QByteArray& helloKey() const noexcept;

private:
  /** Cleanses the key bytes when this is their last holder; a shared copy is left to the last one. */
  void wipe() noexcept;

  QByteArray m_datagramKey;
  QByteArray m_helloKey;
};

// Inline Functions
inline bool NetworkPasswordKeys::isValid() const noexcept { return !m_datagramKey.isEmpty() && !m_helloKey.isEmpty(); }
inline const QByteArray& NetworkPasswordKeys::datagramKey() const noexcept { return m_datagramKey; }
inline const QByteArray& NetworkPasswordKeys::helloKey() const noexcept { return m_helloKey; }

#endif // MM_NETWORKPASSWORDKEYS_H
