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

#ifndef MM_RELAYREFUSALPAYLOAD_H
#define MM_RELAYREFUSALPAYLOAD_H

#include <QByteArray>
#include <QMetaType>
#include <QUuid>

/**
 * @class RelayRefusalPayload
 * @brief Network payload carried by a Message::Type::RelayRefusal message: "I could not forward the envelope you gave me, and here is why".
 *
 * Sent by a relay hop back to whichever peer handed it the envelope --
 * never further, never to the origin directly: each hop only knows its
 * own previous hop, the same "no topology leaks" rule as the envelope
 * itself. The previous hop either is the origin (which re-routes) or
 * passes the refusal back one more hop.
 *
 * **Reason is an append-only wire enum** with a trailing NumReasons
 * sentinel; a value outside the range (a newer hop's reason) reads as
 * NoRoute, so the origin still learns its envelope went nowhere.
 */
class RelayRefusalPayload
{
public:
  enum class Reason : quint8
  {
    NoRoute = 0,         /**< The hop has no online, usable next hop toward the final recipient. */
    HopLimitReached = 1, /**< The envelope arrived with no hop budget left. */
    RelayDisabled = 2,     /**< The hop's own relay mode is Off. */
    OutsideRelayScope = 3, /**< The hop relays only for its contacts, and neither the origin nor the final recipient is one. */
    RateLimited = 4,       /**< The origin exceeded the hop's per-origin envelope or byte budget. */
    NumReasons           /**< Sentinel one past the last real reason -- range check only, never sent. */
  };

  /** @brief Constructs an empty (invalid) payload. */
  RelayRefusalPayload() = default;

  /**
   * @brief Constructs a refusal for one envelope.
   * @param envelope_id The refused envelope's own RelayEnvelopePayload::envelopeId().
   * @param reason Why it could not be forwarded.
   */
  RelayRefusalPayload( const QUuid& envelope_id, Reason reason );

  /** @brief The refused envelope's id. */
  [[nodiscard]] inline const QUuid& envelopeId() const noexcept;

  /** @brief Why the envelope could not be forwarded. */
  [[nodiscard]] inline Reason reason() const noexcept;

  /**
   * @brief Serializes this payload into its binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag, false if the buffer is malformed, of an unsupported version, or names no envelope.
   * @return The reconstructed payload; default-constructed on failure.
   */
  [[nodiscard]] static RelayRefusalPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_envelopeId;
  Reason m_reason{ Reason::NoRoute };
};

inline const QUuid& RelayRefusalPayload::envelopeId() const noexcept { return m_envelopeId; }
inline RelayRefusalPayload::Reason RelayRefusalPayload::reason() const noexcept { return m_reason; }

Q_DECLARE_METATYPE( RelayRefusalPayload )

#endif // MM_RELAYREFUSALPAYLOAD_H
