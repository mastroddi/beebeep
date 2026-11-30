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

#ifndef MM_ARCHIVEDCHATSTORE_H
#define MM_ARCHIVEDCHATSTORE_H

#include "CoreTypes.h"

#include <QSet>

class QSettings;

/**
 * @namespace ArchivedChatStore
 * @brief Persists which chats the local user archived, across restarts.
 *
 * **Deliberately a QSettings store, not a database column**, for
 * MutedChatStore's own reason: a private 1-to-1 chat has no row of its
 * own (GroupManager::privateGroupForUser() makes it in memory, and
 * saveGroup() writes CustomGroup rows only), so a flag on the chat's record
 * would vanish for every private chat at the next start. One JSON array
 * under `Chat/ArchivedChats`, loaded once into Core
 * (Core::initializeLocalUser()) and rewritten whole on every change.
 *
 * **Only what the user archived by hand**: a private chat whose peer the
 * inactive-user sweep hid is archived by Core::isChatArchived()'s own
 * rule, never written here, so it returns to the chat list by itself when
 * the peer comes back.
 *
 * **The ids are this installation's own chat ids** -- the console's chatId
 * convention: a peer's user id for the private chat with her, a group's
 * id. Per-installation VNumbers, stable here (the users and groups tables
 * keep them) and never sent to anyone.
 */
namespace ArchivedChatStore
{

/**
 * @brief Loads the archived chats.
 * @param settings Backing store; must already be open/usable.
 * @return The ids of the chats archived by hand; empty when none is or nothing was ever saved.
 */
[[nodiscard]] QSet<VNumber> loadAll( QSettings& settings );

/**
 * @brief Rewrites the whole set of archived chats.
 * @param settings Backing store; must already be open/usable.
 * @param archived_chat_ids The complete current state -- a chat absent from it is not archived by hand.
 */
void save( QSettings& settings, const QSet<VNumber>& archived_chat_ids );

} // namespace ArchivedChatStore

#endif // MM_ARCHIVEDCHATSTORE_H
