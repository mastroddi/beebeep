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

#ifndef MM_USERPROFILEPAYLOAD_H
#define MM_USERPROFILEPAYLOAD_H

#include "UserProfile.h"

#include <QByteArray>
#include <QMetaType>

/**
 * @class UserProfilePayload
 * @brief Network payload carried by a Message::Type::UserProfile message, sent only in answer to a UserProfileRequest.
 *
 * Distinct from UserProfile itself the same way ChatMessagePayload is
 * distinct from ChatMessage: this is only what needs to cross the wire,
 * serialized with QDataStream on the same compact binary path as every
 * other Message payload, pinned to QDataStream::Qt_6_0 forever.
 *
 * Deliberately does not carry UserProfile::avatar() yet -- an avatar can
 * be an arbitrarily large image, and folding it into this exchange
 * without first deciding on compression/size limits would defeat the
 * very bandwidth-saving reason this conditional request/response exists
 * in the first place (see UserProfileRequestPayload). Avatar sync is
 * left as a deliberately separate, not-yet-designed piece of work.
 */
class UserProfilePayload
{
public:
  /** @brief Constructs an empty (all-default) network payload. */
  UserProfilePayload() = default;

  /**
   * @brief Constructs a network payload from a UserProfile value.
   * @param profile The profile to carry over the wire (its avatar() is not included -- see class comment).
   */
  explicit UserProfilePayload( const UserProfile& profile );

  /** @brief Returns the carried profile (never has an avatar -- see class comment). */
  [[nodiscard]] inline const UserProfile& profile() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed UserProfilePayload; default-constructed on failure.
   */
  [[nodiscard]] static UserProfilePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  UserProfile m_profile;
};

// Inline Functions
inline const UserProfile& UserProfilePayload::profile() const noexcept { return m_profile; }

Q_DECLARE_METATYPE( UserProfilePayload )

#endif // MM_USERPROFILEPAYLOAD_H
