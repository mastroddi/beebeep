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

#ifndef MM_PINNEDMESSAGESTORE_H
#define MM_PINNEDMESSAGESTORE_H

#include "CoreTypes.h"

#include <QHash>
#include <QUuid>

class QSettings;

/**
 * @namespace PinnedMessageStore
 * @brief Persists "which message is currently pinned in each chat" across restarts.
 *
 * Deliberately not stored on Group/ChatMessage themselves, despite section
 * 6's own "most naturally on Group/the chat's own record" framing: a
 * PrivateGroup entry (GroupManager::privateGroupForUser()) is never itself
 * persisted -- Group::toJsonObject()/saveGroup() only ever write a
 * CustomGroup row (see Group::toJsonObject()'s own doc comment, "every
 * persisted row is a CustomGroup by construction") -- so a pin recorded on
 * a private 1-to-1 chat's own in-memory Group would silently vanish on
 * every restart. A small dedicated QSettings-backed store instead, same
 * shape as ListenPortStore/NetworkPasswordStore, works uniformly for the
 * Default chat, a CustomGroup, and a private chat alike -- one JSON blob
 * under a single settings key, mapping chat_id -> the one pinned
 * message's uuid, loaded once into Core's own resident
 * m_pinnedMessageByChatId cache (Core::initializeLocalUser()) and
 * rewritten whole on every pin/unpin (pinning is rare; no need for a
 * finer-grained update).
 */
namespace PinnedMessageStore
{

/**
 * @brief Loads every currently-pinned message, one entry per chat with something pinned.
 * @param settings Backing store; must already be open/usable.
 * @return chat_id -> pinned message uuid; a chat with nothing pinned is simply absent, never present with a null uuid.
 */
QHash<VNumber, QUuid> loadAll( QSettings& settings );

/**
 * @brief Rewrites the entire pinned-message map.
 * @param settings Backing store; must already be open/usable.
 * @param pinned_message_by_chat_id The complete current state -- a chat absent from this map is persisted as having nothing pinned.
 */
void save( QSettings& settings, const QHash<VNumber, QUuid>& pinned_message_by_chat_id );

} // namespace PinnedMessageStore

#endif // MM_PINNEDMESSAGESTORE_H
