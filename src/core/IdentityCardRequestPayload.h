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

#ifndef MM_IDENTITYCARDREQUESTPAYLOAD_H
#define MM_IDENTITYCARDREQUESTPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class IdentityCardRequestPayload
 * @brief Network payload carried by a Message::Type::IdentityCardRequest message: the uuids whose identity cards the sender asks for.
 *
 * Asked of the peer whose gossip named those uuids, for the ones known
 * here only as gossip made them -- a uuid, an address, a key, and the
 * uuid-derived stand-in name. The answer is an IdentityCardsPayload.
 * **Deliberately a direct-link question**: what the answerer may hand over
 * depends on what it gossips to the asker, so it is never relayed.
 */
class IdentityCardRequestPayload
{
public:
  /** @brief Constructs an empty request. */
  IdentityCardRequestPayload() = default;

  /**
   * @brief Constructs a request for user_uuids' cards.
   * @param user_uuids The uuids asked for, at most maxUuids() of them.
   */
  explicit IdentityCardRequestPayload( const QList<QUuid>& user_uuids );

  /** @brief The uuids asked for. */
  [[nodiscard]] inline const QList<QUuid>& userUuids() const noexcept;

  /** @brief The most uuids one request carries: what one peer-list gossip can name, and what a reader accepts. */
  [[nodiscard]] static qsizetype maxUuids() noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated or names more than maxUuids() uuids.
   * @return Reconstructed IdentityCardRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static IdentityCardRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<QUuid> m_userUuids;
};

// Inline Functions
inline const QList<QUuid>& IdentityCardRequestPayload::userUuids() const noexcept { return m_userUuids; }

Q_DECLARE_METATYPE( IdentityCardRequestPayload )

#endif // MM_IDENTITYCARDREQUESTPAYLOAD_H
