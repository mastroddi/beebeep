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


#ifndef MM_COMPACTSEALEDPAYLOAD_H
#define MM_COMPACTSEALEDPAYLOAD_H

#include <QByteArray>

class CompactPairKeys;

/**
 * @class CompactSealedPayload
 * @brief A compact packet sealed to one person: CompactEnvelopeKind::Sealed, AES-256-GCM under the pair's K_seal.
 *
 *     version 1 | kind 1 | tag 4 | nonce 12 | ciphertext of (content kind 1 | content) | GCM tag 16
 *
 * 34 bytes around the content, its kind hidden too. The AAD is the first 18
 * bytes (version, kind, tag, nonce). The tag is
 * HMAC-SHA256( K_tag, sender key || recipient key || nonce )[0..4]: nobody
 * else can compute or link it, so **no person is named on the air**; a
 * recipient tries its contacts' tags (isFromPeer()), and the GCM check
 * (open()) decides -- a false match costs one failed check, never a wrong
 * sender.
 *
 * **Deliberately a random 12-byte nonce**: one derived from the message id
 * would save 12 bytes and break GCM for good the first time a restored
 * backup repeats a counter. It also renews the tag of every packet, so no
 * clock and no epoch decide recognition. **Deliberately a 16-byte GCM tag**:
 * the standard, AesGcm's own.
 *
 * **Deliberately nothing grows outside the ciphertext**: the content runs to
 * the GCM tag, so a byte appended to the packet is tampering and fails the
 * check. What a later version needs travels inside, in the content's own
 * version-gated fields, covered by GCM.
 */
class CompactSealedPayload
{
public:
  /** @brief The bytes a Sealed envelope adds around content kind and content. */
  static constexpr qsizetype c_overhead = 34;

  CompactSealedPayload() = default;

  /**
   * @brief Seals content from the local side of keys to its peer, under a fresh random nonce.
   * @param keys The pair's keys, derived at the sender.
   * @param content_kind A CompactContentKind; 0 is refused.
   * @param content The content's bytes.
   * @param ok Set to true on success.
   * @return The sealed payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactSealedPayload seal( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, bool* ok = nullptr );

  /** @brief As seal(), under the given 12-byte nonce: only for a fixed byte vector, a repeated nonce breaks GCM. */
  [[nodiscard]] static CompactSealedPayload sealWithNonce( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content, const QByteArray& nonce, bool* ok = nullptr );

  /** @brief True when the tag is the one keys' peer would compute sending to the local side: a hint, open() decides. */
  [[nodiscard]] bool isFromPeer( const CompactPairKeys& keys ) const;

  /**
   * @brief Opens the payload with the pair's K_seal.
   * @param keys The pair's keys, derived at the recipient.
   * @param content_kind Set to the content's kind, as the byte sealed (one from the sentinel up is a newer build's).
   * @param content Set to the content's bytes.
   * @return False, the out parameters untouched, when the GCM check fails or the content kind is 0.
   */
  [[nodiscard]] bool open( const CompactPairKeys& keys, quint8& content_kind, QByteArray& content ) const;

  [[nodiscard]] inline const QByteArray& tag() const noexcept;
  [[nodiscard]] inline const QByteArray& nonce() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a packet built by toByteArray(), by this or a newer build.
   * @param bytes The packet (untrusted).
   * @param ok Set to false for a stream too short to hold a sealed content kind, or a kind byte other than Sealed.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactSealedPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray associatedData() const;

  quint8 m_version{ 0 };
  QByteArray m_tag;
  QByteArray m_nonce;
  QByteArray m_ciphertext;
  QByteArray m_gcmTag;
};

// Inline Functions
inline const QByteArray& CompactSealedPayload::tag() const noexcept { return m_tag; }
inline const QByteArray& CompactSealedPayload::nonce() const noexcept { return m_nonce; }

#endif // MM_COMPACTSEALEDPAYLOAD_H
