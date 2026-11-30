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

#ifndef MM_USERAVATARREQUESTPAYLOAD_H
#define MM_USERAVATARREQUESTPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>

/**
 * @class UserAvatarRequestPayload
 * @brief Network payload carried by a Message::Type::UserAvatarRequest message.
 *
 * Same shape and conditional-fetch reasoning as UserProfileRequestPayload
 * (see its own class comment), applied to UserAvatar::lastModified()
 * instead of UserProfile's: a null/never-received timestamp round-trips
 * as 0 on the wire, which already means "send me your avatar
 * unconditionally" with no separate flag needed, for the same reason.
 */
class UserAvatarRequestPayload
{
public:
  /** @brief Constructs an empty request, equivalent to "I have no avatar of yours yet". */
  UserAvatarRequestPayload() = default;

  /**
   * @brief Constructs a request carrying what the sender believes is the recipient's current avatar version.
   * @param known_last_modified The sender's currently-stored UserAvatar::lastModified() for the recipient; null/invalid if never received one.
   */
  explicit UserAvatarRequestPayload( const QDateTime& known_last_modified );

  /** @brief Returns the carried timestamp; null/invalid if the sender has never received an avatar for the recipient. */
  [[nodiscard]] inline const QDateTime& knownLastModified() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed UserAvatarRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserAvatarRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QDateTime m_knownLastModified;
};

// Inline Functions
inline const QDateTime& UserAvatarRequestPayload::knownLastModified() const noexcept { return m_knownLastModified; }

Q_DECLARE_METATYPE( UserAvatarRequestPayload )

#endif // MM_USERAVATARREQUESTPAYLOAD_H
