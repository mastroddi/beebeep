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

class SigningIdentity;

/**
 * @class ByePayload
 * @brief A node's signed withdrawal of its reachability claim, the Bye datagram: anonymous, as its Announce.
 *
 * The Announce id and a counter of that id, signed by the id's own key
 * under SigningLabels::c_bye in SignedPayloadLayout's layout, so it
 * verifies against its id alone. One broadcast withdraws the claim for the
 * whole domain where the TCP close tells one link at a time; only a
 * shortcut, correctness never depends on it (a lost Bye ends in the
 * lease's expiry). Only a receiver that knows whose the id is (a binding
 * told on a link) can read it as a person's departure.
 */
class ByePayload
{
public:
  /** @brief Constructs an empty (all-default, unsigned) payload. */
  ByePayload() = default;

  /** @brief Constructs an unsigned Bye carrying counter (the id's sequence, shared with its Announces); sign() sets the id. */
  explicit ByePayload( quint64 counter ) noexcept;

  /** @brief The id withdrawn: the 32-byte key it is signed with. */
  [[nodiscard]] inline const QByteArray& id() const noexcept;
  [[nodiscard]] inline quint64 counter() const noexcept;

  /** @brief Signs the counter with the id's own key, which becomes id(); false (left unsigned) for an invalid key. */
  [[nodiscard]] bool sign( const SigningIdentity& id_key );

  /** @brief True only when the signature is id()'s, over the bytes as they arrived (or as sign() signed them). Silent on failure. */
  [[nodiscard]] bool verify() const;

  [[nodiscard]] inline const QByteArray& signature() const noexcept;

  /** @brief True when the id and the signature have their sizes. */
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

  QByteArray m_id;
  quint64 m_counter{ 0 };
  QByteArray m_signature;
  QByteArray m_signedBytes; // what the signature covers: as received, or as sign() signed it
};

// Inline Functions
inline const QByteArray& ByePayload::id() const noexcept { return m_id; }
inline quint64 ByePayload::counter() const noexcept { return m_counter; }
inline const QByteArray& ByePayload::signature() const noexcept { return m_signature; }

#endif // MM_BYEPAYLOAD_H
