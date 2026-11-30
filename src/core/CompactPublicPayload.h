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



#ifndef MM_COMPACTPUBLICPAYLOAD_H
#define MM_COMPACTPUBLICPAYLOAD_H

#include "CompactEnvelopeKind.h"

#include <QByteArray>

class SigningIdentity;

/**
 * @class CompactPublicPayload
 * @brief A compact packet to whoever hears it, signed by the key it carries whole: CompactEnvelopeKind::Public, or PublicUrgent for a call for help.
 *
 *     version 1 | kind 1 | public key 32 | signature 64 | sent 4 | content kind 1 | content
 *
 * 103 bytes around the content. The **public key** is the sender's Ed25519
 * key, carried whole, so a stranger verifies the packet with nothing
 * pinned: a person's rotating session key, or a venue's stable one. No
 * short id and no "to": it is to whoever hears it. Signed under
 * SigningLabels::c_compactPublic over label || NUL || version || kind ||
 * public key || every byte after the signature, so whatever a newer build
 * appends inside the content stays signed.
 *
 * **Deliberately the sent time in the envelope, at a fixed offset**: every
 * relay judges a public packet's freshness and its sender's rate whatever
 * the content, a content kind it does not know included. Epoch seconds, to
 * 2106. **Deliberately written whole, never in Fragments**: a relay must
 * see the kind, the time and the content kind of every public packet, which
 * a piece hides; up to the largest envelope a relay carries.
 *
 * A payload keeps the bytes its signature covers exactly as they arrived.
 */
class CompactPublicPayload
{
public:
  /** @brief The bytes a Public envelope adds around its content, the content kind included. */
  static constexpr qsizetype c_overhead = 103;

  /** @brief The size of the carried Ed25519 public key. */
  static constexpr qsizetype c_publicKeySize = 32;

  /** @brief Where the sent time begins in a packet: a relay reads it there without decoding the rest. */
  static constexpr qsizetype c_sentOffset = 98;

  CompactPublicPayload() = default;

  /**
   * @brief Constructs an unsigned packet.
   * @param kind Public, or PublicUrgent for a call for help; any other kind leaves the packet not well formed.
   * @param sent_at_secs The sender's clock, epoch seconds.
   * @param content_kind A CompactContentKind.
   * @param content The content's bytes.
   */
  CompactPublicPayload( CompactEnvelopeKind kind, quint32 sent_at_secs, quint8 content_kind, const QByteArray& content );

  [[nodiscard]] inline CompactEnvelopeKind kind() const noexcept;
  [[nodiscard]] inline bool isUrgent() const noexcept;
  [[nodiscard]] inline const QByteArray& publicKey() const noexcept;
  [[nodiscard]] inline quint32 sentAtSecs() const noexcept;
  [[nodiscard]] inline quint8 contentKind() const noexcept;
  [[nodiscard]] inline const QByteArray& content() const noexcept;
  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief Signs every field, the key carried being signing_identity's own; false (left unsigned) for an invalid identity or a packet that is not well formed. */
  [[nodiscard]] bool sign( const SigningIdentity& signing_identity );

  /** @brief True only when the signature is the carried key's, over the bytes as they arrived (or as sign() signed them). */
  [[nodiscard]] bool verify() const;

  /** @brief True for a Public or PublicUrgent kind and a non-zero content kind. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  /** @brief The packet; empty when unsigned. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a packet built by toByteArray(), by this or a newer build. The signature is not checked: verify().
   * @param bytes The packet (untrusted).
   * @param ok Set to false for a truncated stream, a kind byte other than Public or PublicUrgent, or a content kind 0.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactPublicPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray bytesAfterSignature() const;

  CompactEnvelopeKind m_kind{ CompactEnvelopeKind::Public };
  QByteArray m_publicKey;
  quint32 m_sentAtSecs{ 0 };
  quint8 m_contentKind{ 0 };
  QByteArray m_content;
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers, without the label: as received, or as sign() signed it
};

// Inline Functions
inline CompactEnvelopeKind CompactPublicPayload::kind() const noexcept { return m_kind; }
inline bool CompactPublicPayload::isUrgent() const noexcept { return m_kind == CompactEnvelopeKind::PublicUrgent; }
inline const QByteArray& CompactPublicPayload::publicKey() const noexcept { return m_publicKey; }
inline quint32 CompactPublicPayload::sentAtSecs() const noexcept { return m_sentAtSecs; }
inline quint8 CompactPublicPayload::contentKind() const noexcept { return m_contentKind; }
inline const QByteArray& CompactPublicPayload::content() const noexcept { return m_content; }
inline const QByteArray& CompactPublicPayload::signature() const noexcept { return m_signature; }

#endif // MM_COMPACTPUBLICPAYLOAD_H
