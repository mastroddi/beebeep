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

#ifndef MM_LEGACYCIPHER_H
#define MM_LEGACYCIPHER_H

#include <QByteArray>

#include <array>

/**
 * @class LegacyCipher
 * @brief The old BeeBEEP 5.x connection cipher: Rijndael-256 in ECB over 16-byte blocks, keyed with the session key or, for the HELLO pair, with 32 zero bytes.
 *
 * The port of the old `Protocol::encryptByteArray()`/`decryptByteArray()`
 * over the vendored LegacyRijndael code. A trailing partial block, which
 * LegacyCodec's padding makes impossible, passes through in clear exactly as
 * the old code does it.
 *
 * **The handshake cipher is an all-zero key, not base64**: an old HELLO is
 * encrypted while the old `ConnectionSocket::cipherKey()` still falls back to
 * `Settings::password()` -- a 40-char hex hash that is never empty -- and
 * while its protocol version is still 1, so `encryptByteArray()` takes its
 * pre-73 branch, whose inverted size check leaves every key byte 0. The old
 * base64 branch (empty key) is unreachable and not ported.
 *
 * **Deliberately ECB with no IV and no authentication**: that is what the
 * old generation speaks, and the bridge must match it byte for byte. It is
 * confined to legacy peers and flagged in the UI.
 *
 * **Round keys expanded once, not per call**: the old code redid the key
 * schedule for every message; the output is identical.
 */
class LegacyCipher
{
public:
  /** The old generation's key size in bits (`ENCRYPTION_KEYBITS`). */
  static constexpr int c_keyBits = 256;

  /** Rijndael block size in bytes. */
  static constexpr int c_blockSize = 16;

  /** @brief Creates the handshake cipher, the 32-byte all-zero key both HELLOs are encrypted with. */
  LegacyCipher();

  /**
   * @brief Creates the session cipher keyed with cipher_key, the hex string LegacyKeyExchange::cipherKey() returns.
   *
   * An empty cipher_key gives the handshake cipher, as the default constructor.
   */
  explicit LegacyCipher( const QByteArray& cipher_key );
  ~LegacyCipher();

  LegacyCipher( const LegacyCipher& ) = delete;
  LegacyCipher& operator=( const LegacyCipher& ) = delete;
  LegacyCipher( LegacyCipher&& ) = delete;
  LegacyCipher& operator=( LegacyCipher&& ) = delete;

  /** @return True for a session cipher, false for the handshake cipher. */
  [[nodiscard]] inline bool isSessionCipher() const noexcept { return m_isSessionCipher; }

  /** @return plain_text encrypted block by block; empty for empty input. */
  [[nodiscard]] QByteArray encrypt( const QByteArray& plain_text ) const;

  /** @return cipher_text decrypted block by block; empty for empty input. */
  [[nodiscard]] QByteArray decrypt( const QByteArray& cipher_text ) const;

private:
  /** `RKLENGTH(256)` from the vendored Rijndael.h. */
  static constexpr int c_roundKeysLength = c_keyBits / 8 + 28;

  void setupKey( const unsigned char* key );

  bool m_isSessionCipher = false;
  int m_encryptRounds = 0;
  int m_decryptRounds = 0;
  std::array<unsigned long, c_roundKeysLength> m_encryptKeys {};
  std::array<unsigned long, c_roundKeysLength> m_decryptKeys {};
};

#endif // MM_LEGACYCIPHER_H
