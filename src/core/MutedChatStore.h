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

#ifndef MM_MUTEDCHATSTORE_H
#define MM_MUTEDCHATSTORE_H

#include "CoreTypes.h"

#include <QSet>

class QSettings;

/**
 * @namespace MutedChatStore
 * @brief Persists which chats are muted across restarts.
 *
 * **Deliberately a QSettings store, not a database column**, for
 * PinnedMessageStore's own reason: a private 1-to-1 chat has no row of its
 * own (GroupManager::privateGroupForUser() makes it in memory, and
 * saveGroup() writes CustomGroup rows only), so a flag on the chat's record
 * would vanish for every private chat at the next start. One JSON array
 * under `Notifications/MutedChats`, loaded once into Core
 * (Core::initializeLocalUser()) and rewritten whole on every change.
 *
 * **The ids are this installation's own chat ids** -- the console's chatId
 * convention: a peer's user id for the private chat with her, a group's id,
 * ID_DEFAULT_CHAT for the chat with everyone. Per-installation VNumbers,
 * stable here (the users and groups tables keep them) and never sent to
 * anyone.
 */
namespace MutedChatStore
{

/**
 * @brief Loads the muted chats.
 * @param settings Backing store; must already be open/usable.
 * @return The ids of the muted chats; empty when none is muted or nothing was ever saved.
 */
[[nodiscard]] QSet<VNumber> loadAll( QSettings& settings );

/**
 * @brief Rewrites the whole set of muted chats.
 * @param settings Backing store; must already be open/usable.
 * @param muted_chat_ids The complete current state -- a chat absent from it is not muted.
 */
void save( QSettings& settings, const QSet<VNumber>& muted_chat_ids );

} // namespace MutedChatStore

#endif // MM_MUTEDCHATSTORE_H
