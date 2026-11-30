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


#ifndef MM_COMPACTPAIRKEYS_H
#define MM_COMPACTPAIRKEYS_H

#include <QByteArray>

class E2EIdentityKeyExchange;

/**
 * @class CompactPairKeys
 * @brief The keys of compact messages between two people: K_seal (AES-256-GCM), K_tag (HMAC-SHA256) and K_uuid (the messages' uuids).
 *
 * `raw = X25519( local identity, peer identity )`, static-static between
 * the pinned E2E identity keys as the relay's end-to-end layer; then
 * HKDF-SHA256 of raw, info "beebeep-compact-seal-v1" for K_seal,
 * "beebeep-compact-tag-v1" for K_tag and "beebeep-compact-uuid-v1" for
 * K_uuid. Both ends derive the same three keys.
 *
 * **Deliberately a label of its own per use**, not the relay's SHA-256 of
 * raw: a key made for one purpose is never valid for another.
 *
 * **Deliberately both public keys kept with the pair**: every MAC a compact
 * packet carries covers the sender's key then the recipient's, so a
 * symmetric MAC cannot reveal which pair it belongs to. macFromLocal() and
 * macFromPeer() put them in that order, and no caller can swap them.
 */
class CompactPairKeys
{
public:
  /** @brief Constructs an invalid pair, holding nothing. */
  CompactPairKeys() = default;
  ~CompactPairKeys();

  CompactPairKeys( const CompactPairKeys& ) = delete;
  CompactPairKeys& operator=( const CompactPairKeys& ) = delete;
  CompactPairKeys( CompactPairKeys&& ) noexcept = default;
  CompactPairKeys& operator=( CompactPairKeys&& ) = delete; // would drop the old keys without wiping them; nothing needs it

  /**
   * @brief Derives the pair's keys.
   * @param local_identity This installation's E2E identity.
   * @param peer_public_key The other person's pinned 32-byte X25519 identity key.
   * @param ok Set to true on success.
   * @return The pair; invalid on failure (a key of the wrong size, a low-order point).
   */
  [[nodiscard]] static CompactPairKeys derive( const E2EIdentityKeyExchange& local_identity, const QByteArray& peer_public_key, bool* ok = nullptr );

  [[nodiscard]] inline bool isValid() const noexcept;
  [[nodiscard]] inline const QByteArray& localPublicKey() const noexcept;
  [[nodiscard]] inline const QByteArray& peerPublicKey() const noexcept;

  /** @brief K_seal, 32 bytes: the AES-256-GCM key of a Sealed envelope. */
  [[nodiscard]] inline const QByteArray& sealKey() const noexcept;

  /** @brief K_tag, 32 bytes: the HMAC key of a Sealed envelope's tag and a Tagged envelope's slots. */
  [[nodiscard]] inline const QByteArray& tagKey() const noexcept;

  /** @brief K_uuid, 32 bytes: the HMAC key a private message's uuid is derived with (CompactMessageUuid). */
  [[nodiscard]] inline const QByteArray& uuidKey() const noexcept;

  /** @brief HMAC-SHA256( K_tag, local key || peer key || data ), 32 bytes: a MAC on a packet this side sends; empty when invalid. */
  [[nodiscard]] QByteArray macFromLocal( const QByteArray& data ) const;

  /** @brief HMAC-SHA256( K_tag, peer key || local key || data ), 32 bytes: a MAC on a packet the peer sent; empty when invalid. */
  [[nodiscard]] QByteArray macFromPeer( const QByteArray& data ) const;

private:
  QByteArray m_localPublicKey;
  QByteArray m_peerPublicKey;
  QByteArray m_sealKey;
  QByteArray m_tagKey;
  QByteArray m_uuidKey;
};

// Inline Functions
inline bool CompactPairKeys::isValid() const noexcept { return !m_sealKey.isEmpty() && !m_tagKey.isEmpty() && !m_uuidKey.isEmpty(); }
inline const QByteArray& CompactPairKeys::localPublicKey() const noexcept { return m_localPublicKey; }
inline const QByteArray& CompactPairKeys::peerPublicKey() const noexcept { return m_peerPublicKey; }
inline const QByteArray& CompactPairKeys::sealKey() const noexcept { return m_sealKey; }
inline const QByteArray& CompactPairKeys::tagKey() const noexcept { return m_tagKey; }
inline const QByteArray& CompactPairKeys::uuidKey() const noexcept { return m_uuidKey; }

#endif // MM_COMPACTPAIRKEYS_H
