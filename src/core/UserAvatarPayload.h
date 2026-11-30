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

#ifndef MM_USERAVATARPAYLOAD_H
#define MM_USERAVATARPAYLOAD_H

#include "UserAvatar.h"

#include <QByteArray>
#include <QMetaType>

/**
 * @class UserAvatarPayload
 * @brief Network payload carried by a Message::Type::UserAvatar message, sent only in answer to a UserAvatarRequest.
 *
 * Distinct from UserAvatar itself the same way ChatMessagePayload is
 * distinct from ChatMessage: this is only what needs to cross the wire,
 * serialized with QDataStream on the same compact binary path as every
 * other Message payload, pinned to QDataStream::Qt_6_0 forever.
 *
 * The avatar image itself is carried as the PNG bytes UserMedia already
 * holds, passed through untouched in both directions: **never decoded or
 * re-encoded here**. On decode, bytes that fail PngImage::isAcceptableAvatar()
 * (not a PNG, or larger than 512x512 or 2 MiB) are dropped -- the avatar
 * arrives empty, the rest of the payload still applies. The original hash
 * travels alongside the bytes rather than being recomputed on decode.
 *
 * **Only a Photo UserAvatar::avatar() can ever be sent**: a Video or
 * Voice UserMedia stores a local filePath, which is meaningless to
 * send as-is to a remote peer without a real file-transfer mechanism
 * (not designed yet) -- toByteArray() silently encodes "no avatar"
 * for either of those rather than a filePath nobody but this machine
 * can resolve.
 */
class UserAvatarPayload
{
public:
  /** @brief Constructs an empty (no avatar) network payload. */
  UserAvatarPayload() = default;

  /**
   * @brief Constructs a network payload from a UserAvatar value.
   * @param avatar The avatar to carry over the wire; a non-Photo avatar() is sent as "no avatar" -- see class comment.
   */
  explicit UserAvatarPayload( const UserAvatar& avatar );

  /** @brief Returns the carried avatar. */
  [[nodiscard]] inline const UserAvatar& avatar() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed or of an unsupported version.
   * @return Reconstructed UserAvatarPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserAvatarPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  UserAvatar m_avatar;
};

// Inline Functions
inline const UserAvatar& UserAvatarPayload::avatar() const noexcept { return m_avatar; }

Q_DECLARE_METATYPE( UserAvatarPayload )

#endif // MM_USERAVATARPAYLOAD_H
