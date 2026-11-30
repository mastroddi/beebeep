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

#ifndef MM_BLOCKEDUSER_H
#define MM_BLOCKEDUSER_H

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct BlockedUser
 * @brief One row of the `blocked_users` table.
 *
 * Plain data holder with no invariants of its own to protect, same shape
 * as KnownAddress/FileTransferRecord. Deliberately keyed by userUuid,
 * never a VNumber -- same rule as everywhere else on disk/wire: a block
 * must survive this peer's User row itself being removed later (e.g.
 * inactive-user cleanup), and must keep meaning the same peer across a
 * reinstall, neither of which a VNumber guarantees. The name fields are a
 * deliberate snapshot, not a live reach-through into UserProfile --
 * captured once, at block time, purely so Core::blockedUsers() can list
 * *who* is blocked without needing that peer's User row to still exist;
 * they are never refreshed afterward even if the (by then presumably
 * offline) peer's own profile changes.
 */
struct BlockedUser
{
  QUuid userUuid;      /**< The peer's own persistent identity -- the only field actually checked by resolveIncomingPeerIdentity(). */
  QString displayName; /**< Snapshot of UserProfile::displayName() at block time, for identifying this entry in a blocked-users list later. */
  QString firstName;   /**< Snapshot of UserProfile::firstName() at block time; may be empty, same as the profile field itself often is. */
  QString lastName;    /**< Snapshot of UserProfile::lastName() at block time; may be empty, same as the profile field itself often is. */
  QDateTime blockedAt; /**< When Core::blockUser() recorded this entry. */
};

Q_DECLARE_METATYPE( BlockedUser )

#endif // MM_BLOCKEDUSER_H
