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


#ifndef MM_BYEPAYLOAD_H
#define MM_BYEPAYLOAD_H

#include <QByteArray>
#include <QUuid>

class SigningIdentity;

/**
 * @class ByePayload
 * @brief A node's signed withdrawal of its reachability claim, the Bye datagram.
 *
 * uuid and counter, signed under SigningLabels::c_bye in SignedPayloadLayout's
 * layout. One broadcast withdraws the claim for the whole domain where the
 * TCP close tells one link at a time; only a shortcut, correctness never
 * depends on it (a lost Bye ends in the lease's expiry).
 *
 * **Deliberately no key in it**: a Bye is verified with the signing key the
 * receiver already holds for that uuid (pinned, or presented by its
 * Announce); a Bye of a uuid whose key is unknown has nothing to withdraw.
 */
class ByePayload
{
public:
  /** @brief Constructs an empty (all-default, unsigned) payload. */
  ByePayload() = default;

  /** @brief Constructs an unsigned Bye of uuid, carrying counter (AnnounceCounter, shared with the Announces). */
  ByePayload( const QUuid& uuid, quint64 counter ) noexcept;

  [[nodiscard]] inline const QUuid& uuid() const noexcept;
  [[nodiscard]] inline quint64 counter() const noexcept;

  /** @brief Signs uuid and counter with signing_identity; false (left unsigned) for an invalid identity. */
  [[nodiscard]] bool sign( const SigningIdentity& signing_identity );

  /** @brief True only when the signature is signing_public_key's, over the bytes as they arrived (or as sign() signed them). Silent on failure. */
  [[nodiscard]] bool verify( const QByteArray& signing_public_key ) const;

  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief True when the uuid is present and the signature has its size. */
  [[nodiscard]] bool isWellFormed() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload built by toByteArray(), by this or a newer build.
   * @param bytes The payload's bytes, as the datagram carried them (untrusted).
   * @param ok Set to false only for a truncated or malformed stream.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static ByePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  [[nodiscard]] QByteArray fieldBytes() const;

  QUuid m_uuid;
  quint64 m_counter{ 0 };
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};

// Inline Functions
inline const QUuid& ByePayload::uuid() const noexcept { return m_uuid; }
inline quint64 ByePayload::counter() const noexcept { return m_counter; }
inline const QByteArray& ByePayload::signature() const noexcept { return m_signature; }

#endif // MM_BYEPAYLOAD_H
