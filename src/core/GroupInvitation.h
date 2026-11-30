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


#ifndef MM_GROUPINVITATION_H
#define MM_GROUPINVITATION_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct GroupInvitation
 * @brief The invitation block a ChatMessage carries to invite its recipient into a group.
 *
 * Plain data holder. A null groupUuid is its own "no invitation"
 * marker, the idiom ChatMessageAttachment's empty fileName already
 * uses: **the block's presence is the message's kind**, no second
 * field to keep consistent. The inviter is the message's sender, the
 * short text the message's own text. **Never the member list, never a
 * card**: until she accepts she learns nobody's identity, and nobody
 * learns hers.
 *
 * **invitationId is a QUuid, not a counter**: the acceptance signs it
 * with the group's uuid, and a uuid is unique without two admins who
 * invite the same person, or one admin across restarts, coordinating.
 * **The thumbnail itself, not its hash**: the invitee holds no copy of
 * the picture to match a hash against; PngImage's avatar bound keeps
 * it small.
 */
struct GroupInvitation
{
  QUuid groupUuid;           /**< The group she is invited to; null for "no invitation". */
  QString groupName;         /**< Its name when the invitation was written. */
  QString groupColor;        /**< Its color, "#RRGGBB"; empty when none. */
  QByteArray avatarPng;      /**< Its avatar thumbnail, PNG; empty when none or not an acceptable avatar. */
  quint32 memberCount{ 0 };  /**< How many members it had: at most this, never who. */
  QUuid invitationId;        /**< This invitation's own id: what an acceptance names. */
  QDateTime expiresAt;       /**< After this (the inviter's clock) the invitation is void. */

  [[nodiscard]] bool isValid() const noexcept { return !groupUuid.isNull() && !invitationId.isNull(); }
  [[nodiscard]] bool operator==( const GroupInvitation& other ) const = default;
};

Q_DECLARE_METATYPE( GroupInvitation )

#endif // MM_GROUPINVITATION_H
