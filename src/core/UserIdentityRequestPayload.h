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

#ifndef MM_USERIDENTITYREQUESTPAYLOAD_H
#define MM_USERIDENTITYREQUESTPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>

/**
 * @class UserIdentityRequestPayload
 * @brief Network payload carried by a Message::Type::UserIdentityRequest message.
 *
 * Same conditional-fetch shape as UserProfileRequestPayload (see its own
 * class comment for the full reasoning -- "0"/null already means "send me
 * everything", no separate flag needed), just for the narrower
 * displayName/color pair instead of the whole UserProfile. Split out so
 * identity essentials -- needed everywhere a contact row or a group
 * message bubble renders a name -- can stay on today's automatic,
 * ungated, connect-time path even once the rest of UserProfile (email,
 * phone, location, ...) becomes on-demand and authorization-gated.
 *
 * **wantsSigningKey**: the sender holds no signing key for the
 * recipient, so the recipient answers with its identity even when
 * knownLastModified() is current -- at most once per online session. It
 * covers the day a LAN upgrades and a signing key reaching a peer that
 * missed the fan-out, with no timestamp bumped for it.
 */
class UserIdentityRequestPayload
{
public:
  /** @brief Constructs an empty request, equivalent to "I have nothing of yours yet". */
  UserIdentityRequestPayload() = default;

  /**
   * @brief Constructs a request carrying what the sender believes is the recipient's current identity version.
   * @param known_last_modified The sender's currently-stored UserProfile::lastModified() for the recipient; null/invalid if never received one.
   * @param wants_signing_key True when the sender holds no signing key for the recipient: it answers with its identity even when known_last_modified is current.
   */
  explicit UserIdentityRequestPayload( const QDateTime& known_last_modified, bool wants_signing_key = false );

  /** @brief Returns the carried timestamp; null/invalid if the sender has never received an identity for the recipient. */
  [[nodiscard]] inline const QDateTime& knownLastModified() const noexcept;

  /** @brief Whether the sender asks for the recipient's signing key whatever knownLastModified() says -- false in a format 1 request. */
  [[nodiscard]] inline bool wantsSigningKey() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed UserIdentityRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserIdentityRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QDateTime m_knownLastModified;
  bool m_wantsSigningKey{ false };
};

// Inline Functions
inline const QDateTime& UserIdentityRequestPayload::knownLastModified() const noexcept { return m_knownLastModified; }
inline bool UserIdentityRequestPayload::wantsSigningKey() const noexcept { return m_wantsSigningKey; }

Q_DECLARE_METATYPE( UserIdentityRequestPayload )

#endif // MM_USERIDENTITYREQUESTPAYLOAD_H
