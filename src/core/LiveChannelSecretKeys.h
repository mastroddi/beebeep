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

#ifndef MM_LIVECHANNELSECRETKEYS_H
#define MM_LIVECHANNELSECRETKEYS_H

#include "AesGcm.h"

#include <QByteArray>

#include <array>
#include <memory>

struct evp_cipher_ctx_st; // OpenSSL's EVP_CIPHER_CTX, kept out of the header

/**
 * @class LiveChannelSecretKeys
 * @brief What one direction secret of a LiveChannel pair gives: the seal's key, the header mask's key and the receiver ids, each drawn apart by HKDF.
 *
 * **The secret is never a key itself** (QUIC's rule for its traffic
 * secret): the 32 random bytes a side mints and carries in its material
 * derive, with HKDF-SHA256 and no salt,
 *
 *     seal key = HKDF( secret, "beebeep-live-key-v3" )        32 bytes, AES-256-GCM
 *     mask key = HKDF( secret, "beebeep-live-hp-v3" )         32 bytes, AES-256-ECB
 *     id i     = HKDF( secret, "beebeep-live-id-v3" | i )     the first 4 bytes, big-endian, i = 0..15
 *
 * once, when the key object is made, never per packet.
 *
 * **The ids name the side that minted the secret**: a side's frames reach
 * it under the ids of its own send secret, which its peer received beside
 * that secret. So the receiver alone can make them unique on its channel,
 * and mints a new secret when one is 0, repeats, or is another pair's.
 * Id 0 is the direct TCP link's, ids 1 to 15 one per UDP destination, so
 * an observer on two networks never sees one id on both.
 *
 * **The header mask** (headerMask()): one AES block over a 16-byte sample
 * of the ciphertext, through OpenSSL's EVP (AES-NI, the ARMv8 crypto
 * extensions: no tables, constant time). Its context is set up once with
 * the mask key and kept here. Every key and the context are wiped when the
 * object goes; nothing is copied or moved.
 */
class LiveChannelSecretKeys
{
public:
  /** @brief The size of a direction secret. */
  static constexpr int c_secretSize = AesGcm::c_keySize;

  /** @brief The receiver ids one secret gives: id 0 for TCP, 1 to 15 for UDP destinations. */
  static constexpr int c_receiverIdCount = 16;

  /** @brief The bytes a mask covers: the stream id and up to 4 bytes of sequence. */
  static constexpr int c_maskSize = 5;

  /** @brief The sample the mask is drawn from: one AES block. */
  static constexpr int c_sampleSize = 16;

  /**
   * @brief Derives every key and id of secret.
   * @param secret c_secretSize bytes; read in full, never kept.
   * @return Null when the derivation or the cipher set-up failed.
   */
  [[nodiscard]] static std::unique_ptr<LiveChannelSecretKeys> derive( const quint8* secret );

  ~LiveChannelSecretKeys();
  LiveChannelSecretKeys( const LiveChannelSecretKeys& ) = delete;
  LiveChannelSecretKeys& operator=( const LiveChannelSecretKeys& ) = delete;
  LiveChannelSecretKeys( LiveChannelSecretKeys&& ) = delete;
  LiveChannelSecretKeys& operator=( LiveChannelSecretKeys&& ) = delete;

  /** @brief The AES-256-GCM key, c_secretSize bytes. */
  [[nodiscard]] const quint8* sealKey() const noexcept { return m_sealKey.data(); }

  /** @brief Receiver id index, 0 to c_receiverIdCount - 1; 0 for an index out of range. */
  [[nodiscard]] quint32 receiverId( int index ) const noexcept;

  /** @brief True when every id is non-zero and no two are equal: the receiver mints again otherwise. */
  [[nodiscard]] bool idsAreUsable() const noexcept;

  /**
   * @brief The mask of one frame: AES-256-ECB( mask key, sample ), its first c_maskSize bytes.
   * @param sample c_sampleSize bytes of the frame's ciphertext, right after its clear header.
   * @param mask Filled on success.
   * @return False only when the cipher failed.
   */
  [[nodiscard]] bool headerMask( const quint8* sample, std::array<quint8, c_maskSize>& mask ) const;

private:
  LiveChannelSecretKeys();

  struct CipherContextDeleter
  {
    void operator()( evp_cipher_ctx_st* context ) const noexcept;
  };

  std::array<quint8, AesGcm::c_keySize> m_sealKey{};
  std::array<quint32, c_receiverIdCount> m_receiverIds{};
  std::unique_ptr<evp_cipher_ctx_st, CipherContextDeleter> mp_maskContext; ///< EVP_CIPHER_CTX, set up with the mask key
};

#endif // MM_LIVECHANNELSECRETKEYS_H
