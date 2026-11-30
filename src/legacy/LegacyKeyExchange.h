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

#ifndef MM_LEGACYKEYEXCHANGE_H
#define MM_LEGACYKEYEXCHANGE_H

#include <QByteArray>
#include <QString>

/**
 * @class LegacyKeyExchange
 * @brief The old BeeBEEP 5.x ECDH handshake (NIST K-163) for one legacy connection: key pair, public-key string, shared-key string and the session cipher key.
 *
 * The port of the old `ECDH::Keys` class plus `Protocol::createCipherKey()`
 * over the vendored LegacyEcdh arithmetic. Each string format below is the
 * old wire format exactly: the public key as 48 decimal bytes joined by ':',
 * the shared key as the shared point's decimal bytes concatenated and
 * base64url-encoded, the cipher key as the hex hash of that.
 *
 * **Deliberately the OS CSPRNG for the private key**: the old class used
 * its general-purpose `Random::number32()`; this is key material, so it
 * uses `QRandomGenerator::system()` as SecurityManager does, never the
 * project's non-cryptographic Random namespace. The peer cannot tell.
 *
 * **Not authenticated, and weak by today's standards** (80-bit curve,
 * unauthenticated key agreement): it is only ever used with a legacy peer,
 * which cannot do better.
 */
class LegacyKeyExchange
{
public:
  /** Private key length in bytes (ECDH_PRIVATE_KEY_SIZE for K-163). */
  static constexpr int c_privateKeySize = 24;

  /** Public key and shared point length in bytes (ECDH_PUBLIC_KEY_SIZE for K-163). */
  static constexpr int c_publicKeySize = 48;

  LegacyKeyExchange() = default;
  ~LegacyKeyExchange();

  LegacyKeyExchange( const LegacyKeyExchange& ) = delete;
  LegacyKeyExchange& operator=( const LegacyKeyExchange& ) = delete;
  LegacyKeyExchange( LegacyKeyExchange&& ) = delete;
  LegacyKeyExchange& operator=( LegacyKeyExchange&& ) = delete;

  /** @brief Generates a fresh random key pair, discarding any previous one. */
  void create();

  /**
   * @brief Uses private_key instead of a random one -- for tests reproducing a known vector.
   * @return False, leaving the object reset, unless private_key is exactly c_privateKeySize bytes.
   */
  [[nodiscard]] bool createFromPrivateKey( const QByteArray& private_key );

  /** @brief Returns the private key as currently held, i.e. after generatePublicKey() cleared its top bits. Tests only. */
  [[nodiscard]] QByteArray privateKey() const;

  /** @return The public key as the old HELLO carries it (sub-field 6), or an empty string before create(). */
  [[nodiscard]] inline const QString& publicKey() const noexcept { return m_publicKey; }

  /**
   * @brief Computes sharedKey() from the peer's public-key string.
   * @return False, with sharedKey() left empty, if no key pair exists, the string is not 48 numbers in 0-255, or the point is not on the curve.
   *
   * **Stricter than the old parser on purpose**: the old one silently
   * truncated a number above 255 to a byte; no old peer ever sends one, so
   * it is refused here.
   */
  [[nodiscard]] bool generateSharedKey( const QString& other_public_key );

  /** @return The shared key string both sides hash into the cipher key, or empty before a successful generateSharedKey(). */
  [[nodiscard]] inline const QByteArray& sharedKey() const noexcept { return m_sharedKey; }

  /**
   * @brief Derives the session cipher key from a shared key string, as the old `Protocol::createCipherKey()`.
   * @param shared_key The string sharedKey() returned.
   * @param datastream_version The negotiated value, min(own, peer's HELLO sub-field 12): SHA3-256 from 13 up, SHA1 below.
   * @return The lower-case hex digest (64 chars for SHA3-256), or empty for an empty shared_key.
   */
  [[nodiscard]] static QByteArray cipherKey( const QByteArray& shared_key, int datastream_version );

  /** @brief Wipes the key pair and the shared key. */
  void reset();

private:
  void computePublicKey();

  QByteArray m_privateKey;
  QString m_publicKey;
  QByteArray m_sharedKey;
};

#endif // MM_LEGACYKEYEXCHANGE_H
