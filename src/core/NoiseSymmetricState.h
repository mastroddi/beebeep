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


#ifndef MM_NOISESYMMETRICSTATE_H
#define MM_NOISESYMMETRICSTATE_H

#include "NoiseCipherState.h"

#include <QByteArray>

/**
 * @class NoiseSymmetricState
 * @brief The Noise Protocol Framework's SymmetricState (rev. 34, section 5.2) over SHA-256: the chaining key, the handshake hash and a CipherState.
 *
 * HKDF is Noise's own (section 4.3): HMAC-SHA256 keyed by the chaining
 * key, two or three outputs. **Deliberately not HkdfSha256**, whose RFC
 * 5869 form takes no salt: Noise's chaining key is exactly that salt, and
 * the test vectors prove this construction byte for byte.
 *
 * Every secret (ck, the cipher key) is wiped at clear() and at the end.
 */
class NoiseSymmetricState
{
public:
  /** @brief SHA-256's output, the size of h and ck. */
  static constexpr qsizetype c_hashSize = 32;

  NoiseSymmetricState() = default;
  ~NoiseSymmetricState();
  NoiseSymmetricState( const NoiseSymmetricState& ) = delete;
  NoiseSymmetricState& operator=( const NoiseSymmetricState& ) = delete;

  /** @brief InitializeSymmetric(): h from the protocol name (padded, or hashed when longer than 32), ck = h, no key. */
  void initialize( const QByteArray& protocol_name );

  /** @brief MixKey(): ck and a new cipher key from ck and input_key_material. */
  void mixKey( const QByteArray& input_key_material );

  /** @brief MixHash(): h = SHA-256( h || data ). */
  void mixHash( const QByteArray& data );

  /** @brief EncryptAndHash(): encrypted under h when there is a key, then hashed. */
  [[nodiscard]] QByteArray encryptAndHash( const QByteArray& plaintext, bool* ok );

  /** @brief DecryptAndHash(): decrypted under h when there is a key; the ciphertext hashed only when it opened. */
  [[nodiscard]] QByteArray decryptAndHash( const QByteArray& ciphertext, bool* ok );

  /** @brief Split(): the two transport CipherStates' keys, initiator to responder first; ck wiped after. */
  void split( QByteArray& initiator_to_responder, QByteArray& responder_to_initiator );

  /** @brief Whether a cipher key is set: an encrypted payload carries a tag. */
  [[nodiscard]] inline bool hasKey() const noexcept;

  /** @brief The handshake hash, h. */
  [[nodiscard]] inline const QByteArray& handshakeHash() const noexcept;

  /** @brief Whether ck and the cipher key are gone (after clear() or split()). */
  [[nodiscard]] inline bool holdsNoSecret() const noexcept;

  /** @brief Wipes ck, h and the cipher key. */
  void clear();

private:
  QByteArray m_chainingKey;
  QByteArray m_hash;
  NoiseCipherState m_cipher;
};

// Inline Functions
inline bool NoiseSymmetricState::hasKey() const noexcept { return m_cipher.hasKey(); }
inline const QByteArray& NoiseSymmetricState::handshakeHash() const noexcept { return m_hash; }
inline bool NoiseSymmetricState::holdsNoSecret() const noexcept { return m_chainingKey.isEmpty() && !m_cipher.hasKey(); }

#endif // MM_NOISESYMMETRICSTATE_H
