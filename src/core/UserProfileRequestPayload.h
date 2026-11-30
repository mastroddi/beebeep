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

#ifndef MM_USERPROFILEREQUESTPAYLOAD_H
#define MM_USERPROFILEREQUESTPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>

/**
 * @class UserProfileRequestPayload
 * @brief Network payload carried by a Message::Type::UserProfileRequest message.
 *
 * Carries a single timestamp: the recipient's own
 * UserProfile::lastModified() at which the sender last received its
 * extended fields (UserProfile::detailsLastModified() on the sender's
 * side -- never the identity's version, which UserIdentity moves for
 * anyone). The recipient answers with a Message::Type::UserProfile only
 * if its own profile is actually newer than that -- a conditional-fetch
 * pattern (the same idea as HTTP's If-Modified-Since) chosen specifically
 * to avoid re-sending UserProfile's comparatively hefty payload (several
 * text fields plus an avatar) on every reconnect when nothing has
 * actually changed.
 *
 * Deliberately no separate "is this a real question or just a blind
 * request" flag: a never-before-seen peer's User carries a
 * default-constructed UserProfile, whose lastModified() is already null --
 * exactly the same wire value (0, see toByteArray()) a genuine "I have an
 * older copy of yours" question would carry for that field. Since
 * UserProfile::lastModified() is stamped once, immediately, the very first
 * time a real local profile is created (see LocalUserStore), the recipient's
 * own timestamp is essentially never null in practice, so "0" already means
 * "send me everything" without any extra signaling.
 */
class UserProfileRequestPayload
{
public:
  /** @brief Constructs an empty request, equivalent to "I have nothing of yours yet". */
  UserProfileRequestPayload() = default;

  /**
   * @brief Constructs a request carrying what the sender believes is the recipient's current profile version.
   * @param known_last_modified The sender's stored UserProfile::detailsLastModified() for the recipient; null/invalid if never received one.
   */
  explicit UserProfileRequestPayload( const QDateTime& known_last_modified );

  /** @brief Returns the carried timestamp; null/invalid if the sender has never received a profile for the recipient. */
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
   * @return Reconstructed UserProfileRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static UserProfileRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QDateTime m_knownLastModified;
};

// Inline Functions
inline const QDateTime& UserProfileRequestPayload::knownLastModified() const noexcept { return m_knownLastModified; }

Q_DECLARE_METATYPE( UserProfileRequestPayload )

#endif // MM_USERPROFILEREQUESTPAYLOAD_H
