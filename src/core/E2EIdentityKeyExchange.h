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

#ifndef MM_E2EIDENTITYKEYEXCHANGE_H
#define MM_E2EIDENTITYKEYEXCHANGE_H

#include <QByteArray>

/**
 * @class E2EIdentityKeyExchange
 * @brief This installation's persistent identity: its root secret, the X25519 keypair derived from it, and the end-to-end key agreement built on it.
 *
 * The persistent sibling of ConnectionSocketKeyExchange: that class
 * generates a fresh keypair per TCP connection and
 * talks to exactly one peer for that connection's lifetime; this class
 * holds one fixed identity for the whole life of the installation (loaded
 * or generated once by E2EIdentityStore, never regenerated) and can
 * compute a shared secret with any number of different peers over that
 * lifetime, one call at a time -- unlike ConnectionSocketKeyExchange, it
 * never caches "the current shared key" as instance state, since there is
 * no single current peer.
 *
 * **One root, two keys bound by arithmetic**: the stored 32 random bytes
 * are the root; the Ed25519 signing seed is derived from it
 * (Ed25519Utils::deriveSeed(), SigningIdentity), and the X25519 key is that
 * seed's standard conversion (Ed25519Utils::x25519PrivateKeyFromSeed()).
 * A peer holding both public keys checks that they belong together
 * (Ed25519Utils::isIdentityPair()), so no one can bind a signing key of
 * their own to another person's E2E key.
 *
 * Both classes share the same raw X25519Utils primitives and the same
 * "never use the raw ECDH output as a cipher key" policy (this class
 * hashes it with SHA-256, see computeSharedSecretWith(); the link mixes
 * it into an HKDF, see computeRawSecretWith()).
 */
class E2EIdentityKeyExchange
{
public:
  /**
   * @brief Derives the identity from its root; an invalid identity (isValid() false) from a root that is not 32 bytes.
   * @param root_secret This installation's 32 random bytes, as E2EIdentityStore keeps them.
   */
  explicit E2EIdentityKeyExchange( const QByteArray& root_secret );

  /** @brief A new identity from a fresh random root; invalid only when the system's random source fails. */
  [[nodiscard]] static E2EIdentityKeyExchange generate();

  E2EIdentityKeyExchange( const E2EIdentityKeyExchange& ) = delete;
  E2EIdentityKeyExchange& operator=( const E2EIdentityKeyExchange& ) = delete;
  E2EIdentityKeyExchange( E2EIdentityKeyExchange&& ) noexcept = default; // needed for E2EIdentityStore::loadOrCreate()'s by-value return
  E2EIdentityKeyExchange& operator=( E2EIdentityKeyExchange&& ) noexcept = default;

  /**
   * @brief Returns this installation's raw 32 byte X25519 public key -- safe to send to anyone.
   */
  [[nodiscard]] inline const QByteArray& publicKey() const noexcept { return m_publicKey; }

  /**
   * @brief Returns this installation's raw 32 byte X25519 private key, derived from the root -- never leaves this process.
   */
  [[nodiscard]] inline const QByteArray& privateKey() const noexcept { return m_privateKey; }

  /** @brief Returns the 32-byte root every key is derived from: what is stored and kept, never sent. */
  [[nodiscard]] inline const QByteArray& rootSecret() const noexcept { return m_rootSecret; }

  /** @brief Whether the root gave both keys. */
  [[nodiscard]] inline bool isValid() const noexcept { return !m_publicKey.isEmpty(); }

  /**
   * @brief Derives the end-to-end shared key with one peer's public key.
   *
   * The raw ECDH output is not uniformly random, so it is hashed (SHA-256)
   * -- the result is
   * ready to use directly with SecurityManager::encryptBufferWithKey()/
   * decryptBufferWithKey() (both require an exactly 32 byte key).
   * Computed fresh on every call, never cached: this identity's
   * shared secret is different for every peer, so there is nothing
   * meaningful to cache as "the" current one.
   *
   * @param peer_public_key The peer's raw 32 byte X25519 public key.
   * @param out_shared_key Filled with the derived 32 byte key on success; left untouched on failure.
   * @return True on success.
   */
  [[nodiscard]] bool computeSharedSecretWith( const QByteArray& peer_public_key, QByteArray& out_shared_key ) const;

  /**
   * @brief Computes the raw, unhashed X25519 output with one peer's public key.
   *
   * **Only for a caller that feeds it to a KDF itself**: the link
   * handshake mixes this output with two others into one HKDF
   * (ConnectionSocketKeyExchange::generateSessionKey()), where hashing
   * each one first would only add a step. Everything else wants
   * computeSharedSecretWith().
   *
   * @param peer_public_key The peer's raw 32 byte X25519 public key.
   * @param out_raw_secret Filled with the 32 raw bytes on success; left untouched on failure.
   * @return True on success.
   */
  [[nodiscard]] bool computeRawSecretWith( const QByteArray& peer_public_key, QByteArray& out_raw_secret ) const;

private:
  QByteArray m_rootSecret;
  QByteArray m_privateKey;
  QByteArray m_publicKey;
};

#endif // MM_E2EIDENTITYKEYEXCHANGE_H
