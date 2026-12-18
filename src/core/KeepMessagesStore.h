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

#ifndef MM_KEEPMESSAGESSTORE_H
#define MM_KEEPMESSAGESSTORE_H

#include "CoreTypes.h"
#include "MessageRetention.h"

#include <QHash>

class QSettings;

/**
 * @namespace KeepMessagesStore
 * @brief Persists how long the messages are kept: the general rule and the chats' own.
 *
 * `Chat/KeepMessages` holds the general rule's word, `Chat/KeepMessagesByChat`
 * one JSON object of chat id and word, beside the muted and archived chats
 * and for the same reason (MutedChatStore): a private chat has no row of
 * its own. Ids are this installation's own.
 *
 * **A word not known is Forever, with a warning**: an error never deletes,
 * and a chat's choice that cannot be read is never replaced by a general
 * rule that does.
 */
namespace KeepMessagesStore
{

/** @brief The general rule; Forever when nothing was ever saved. */
[[nodiscard]] MessageRetention::Rule loadGeneralRule( const QSettings& settings );

/** @brief Writes the general rule. */
void saveGeneralRule( QSettings& settings, MessageRetention::Rule rule );

/** @brief The rule of each chat that has its own; a chat absent follows the general one. */
[[nodiscard]] QHash<VNumber, MessageRetention::Rule> loadChatRules( const QSettings& settings );

/** @brief Rewrites the chats' own rules, whole. */
void saveChatRules( QSettings& settings, const QHash<VNumber, MessageRetention::Rule>& rule_by_chat_id );

} // namespace KeepMessagesStore

#endif // MM_KEEPMESSAGESSTORE_H
