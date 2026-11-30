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

#ifndef MM_USERAVATAR_H
#define MM_USERAVATAR_H

#include "UserMedia.h"

#include <QDateTime>
#include <QMetaType>

/**
 * @class UserAvatar
 * @brief Owns a peer's single avatar picture and when it was last changed.
 *
 * An aggregate on User, split out of UserProfile: an avatar is small
 * enough, and universally relevant enough, to push proactively to every
 * peer right after connecting (see Core::onPeerConnected()).
 *
 * lastModified() exists for the exact same reason UserProfile's does:
 * a conditional request/response (UserAvatarRequestPayload/UserAvatarPayload)
 * avoids resending the avatar's own bytes on every reconnect when nothing
 * has changed.
 */
class UserAvatar
{
public:
  /** @brief Constructs an empty avatar: no picture, no lastModified(). */
  UserAvatar() = default;

  /** @brief Returns the avatar media object. */
  [[nodiscard]] inline const UserMedia& avatar() const noexcept;
  /** @brief Sets the avatar media using an existing UserMedia instance. */
  inline void setAvatar( const UserMedia& media );
  /**
   * @brief Sets the avatar to a Photo holding png_bytes; empty bytes clear it.
   * @param png_bytes The picture as PNG bytes -- the caller checks them (PngImage::isAcceptableAvatar()).
   */
  void setAvatarPng( const QByteArray& png_bytes );

  /** @brief Returns when the avatar was last changed, or a null/invalid QDateTime if never recorded. */
  [[nodiscard]] inline const QDateTime& lastModified() const noexcept;
  /** @brief Sets when the avatar was last changed. */
  inline void setLastModified( const QDateTime& dt );

private:
  UserMedia m_avatar;
  QDateTime m_lastModified;
};

// Inline Functions
inline const UserMedia& UserAvatar::avatar() const noexcept { return m_avatar; }
inline void UserAvatar::setAvatar( const UserMedia& media ) { m_avatar = media; }
inline const QDateTime& UserAvatar::lastModified() const noexcept { return m_lastModified; }
inline void UserAvatar::setLastModified( const QDateTime& dt ) { m_lastModified = dt; }

Q_DECLARE_METATYPE( UserAvatar )

#endif // MM_USERAVATAR_H
