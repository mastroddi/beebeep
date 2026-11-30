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


#ifndef MM_COMPACTSIGNEDPAYLOAD_H
#define MM_COMPACTSIGNEDPAYLOAD_H

#include "CompactShortId.h"

#include <QByteArray>

class SigningIdentity;

/**
 * @class CompactSignedPayload
 * @brief A compact packet signed in clear: CompactEnvelopeKind::Signed, Ed25519 by the sender's signing key.
 *
 *     version 1 | kind 1 | signature 64 | from 8 | to 8 | callsign length 1 | callsign 0-15 | content kind 1 | content
 *
 * 83 bytes and the callsign around the content. Signed under
 * SigningLabels::c_compact over label || NUL || version || kind || every
 * byte after the signature: the signature second, as SignedPayloadLayout, so
 * whatever a newer build appends (inside the content, which runs to the end)
 * stays signed. **Deliberately not SignedPayloadLayout itself**: its
 * QDataStream signature carries a 4-byte length a narrow link cannot spend.
 *
 * from and to are CompactShortId: hints that pick the candidate keys; to is
 * null for a beep or a presence. The callsign is the station's in amateur
 * mode, empty otherwise; isWellFormed() wants uppercase letters, digits, '/'
 * and '-' only, up to c_maxCallsignSize. A Signed packet carries no key: a
 * stranger's cannot be verified at all.
 *
 * A payload keeps the bytes its signature covers exactly as they arrived.
 */
class CompactSignedPayload
{
public:
  /** @brief The bytes a Signed envelope adds around content kind, content and callsign. */
  static constexpr qsizetype c_overhead = 83;

  /** @brief The longest callsign a well-formed packet carries. */
  static constexpr qsizetype c_maxCallsignSize = 15;

  CompactSignedPayload() = default;

  /** @brief Constructs an unsigned packet; content_kind is a CompactContentKind. */
  CompactSignedPayload( const CompactShortId& from, const CompactShortId& to, const QByteArray& callsign, quint8 content_kind, const QByteArray& content );

  [[nodiscard]] inline const CompactShortId& from() const noexcept;
  [[nodiscard]] inline const CompactShortId& to() const noexcept;
  [[nodiscard]] inline const QByteArray& callsign() const noexcept;
  [[nodiscard]] inline quint8 contentKind() const noexcept;
  [[nodiscard]] inline const QByteArray& content() const noexcept;
  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief Signs every field with signing_identity; false (left unsigned) for an invalid identity or a packet that is not well formed. */
  [[nodiscard]] bool sign( const SigningIdentity& signing_identity );

  /** @brief True only when the signature is signing_public_key's, over the bytes as they arrived (or as sign() signed them). */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  /** @brief True for a callsign of the allowed characters and length and a non-zero content kind. */
  [[nodiscard]] bool isWellFormed() const;

  /** @brief The packet; empty when unsigned. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a packet built by toByteArray(), by this or a newer build.
   * @param bytes The packet (untrusted).
   * @param ok Set to false for a truncated stream, a kind byte other than Signed, or a content kind 0.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CompactSignedPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray bytesAfterSignature() const;

  CompactShortId m_from;
  CompactShortId m_to;
  QByteArray m_callsign;
  quint8 m_contentKind{ 0 };
  QByteArray m_content;
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};

// Inline Functions
inline const CompactShortId& CompactSignedPayload::from() const noexcept { return m_from; }
inline const CompactShortId& CompactSignedPayload::to() const noexcept { return m_to; }
inline const QByteArray& CompactSignedPayload::callsign() const noexcept { return m_callsign; }
inline quint8 CompactSignedPayload::contentKind() const noexcept { return m_contentKind; }
inline const QByteArray& CompactSignedPayload::content() const noexcept { return m_content; }
inline const QByteArray& CompactSignedPayload::signature() const noexcept { return m_signature; }

#endif // MM_COMPACTSIGNEDPAYLOAD_H
