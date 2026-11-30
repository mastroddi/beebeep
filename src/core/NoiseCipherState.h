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


#ifndef MM_NOISECIPHERSTATE_H
#define MM_NOISECIPHERSTATE_H

#include <QByteArray>

/**
 * @class NoiseCipherState
 * @brief The Noise Protocol Framework's CipherState (rev. 34, section 5.1) for AESGCM: a key, a 64-bit counter, AEAD with associated data.
 *
 * The nonce is 4 zero bytes then the counter, big-endian (Noise 12.4);
 * encrypt and decrypt each spend one. With no key both pass the plaintext
 * through, as the framework says. A counter at its last value refuses:
 * Noise reserves 2^64 - 1.
 *
 * **Deliberately AES-256-GCM from AesGcm**, the one AEAD the links use
 * already; no primitive of its own here.
 */
class NoiseCipherState
{
public:
  /** @brief The size of the key, of AES-256. */
  static constexpr qsizetype c_keySize = 32;

  NoiseCipherState() = default;
  ~NoiseCipherState();
  NoiseCipherState( const NoiseCipherState& ) = delete;
  NoiseCipherState& operator=( const NoiseCipherState& ) = delete;
  NoiseCipherState( NoiseCipherState&& other ) noexcept;
  NoiseCipherState& operator=( NoiseCipherState&& other ) noexcept;

  /** @brief InitializeKey(): key (32 bytes, or empty for none) and the counter back to 0. */
  void initializeKey( const QByteArray& key );

  /** @brief Sets the counter, for a test of its last values only: no link calls it. */
  inline void setCounterForTesting( quint64 counter ) noexcept;

  /** @brief HasKey(). */
  [[nodiscard]] inline bool hasKey() const noexcept;

  /** @brief The key, for Split()'s caller to hand to the transport; empty without one. */
  [[nodiscard]] inline const QByteArray& key() const noexcept;

  /**
   * @brief EncryptWithAd(): the ciphertext and its 16-byte tag, or the plaintext itself with no key.
   * @param associated_data Authenticated by the tag, never encrypted: the handshake hash, as the symmetric state passes it.
   * @param plaintext The bytes to encrypt.
   * @param ok False on a spent counter or a failed encryption; the result is then empty.
   */
  [[nodiscard]] QByteArray encryptWithAd( const QByteArray& associated_data, const QByteArray& plaintext, bool* ok );

  /**
   * @brief DecryptWithAd(): the plaintext, or the ciphertext itself with no key.
   * @param associated_data The same bytes the sender authenticated: the handshake hash, as the symmetric state passes it.
   * @param ciphertext The ciphertext followed by its 16-byte tag.
   * @param ok False on a failed authentication, a ciphertext shorter than its tag or a spent counter; the counter is spent only on success.
   */
  [[nodiscard]] QByteArray decryptWithAd( const QByteArray& associated_data, const QByteArray& ciphertext, bool* ok );

private:
  [[nodiscard]] QByteArray nonce() const;

  QByteArray m_key;
  quint64 m_counter{ 0 };
};

// Inline Functions
inline bool NoiseCipherState::hasKey() const noexcept { return !m_key.isEmpty(); }
inline const QByteArray& NoiseCipherState::key() const noexcept { return m_key; }
inline void NoiseCipherState::setCounterForTesting( quint64 counter ) noexcept { m_counter = counter; }

#endif // MM_NOISECIPHERSTATE_H
