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

#ifndef MM_CHATWINDOWMODELS_H
#define MM_CHATWINDOWMODELS_H

#include "ChatArchiveEntryModel.h"
#include "ChatMessageListModel.h"
#include "PluginActionsModel.h"
#include "PrefixFilterProxyModel.h"
#include "RecipientListModel.h"

#include <QQmlContext>

class AttachmentThumbnailCache;
class EmojiController;
class UserListModel;
struct ChatWindowServices;

/**
 * @class ChatWindowModels
 * @brief The models that hold one chat at a time, made once more for a chat in a window of its own, and the QML context that shows them.
 *
 * **The same names as the main window's**: context() puts this chat's
 * models in front of the application's, so the conversation's QML is one
 * file for both places and knows nothing of windows. Whatever is asked by
 * chat id, or is the same for everybody, stays the application's.
 *
 * Built for every platform, as the main window's models are prepared by it
 * too (one place for both); only a computer makes one, through ChatWindows.
 *
 * The window goes before this object: what it shows reads these models.
 */
class ChatWindowModels
{
public:
  explicit ChatWindowModels( const ChatWindowServices& services );

  ChatWindowModels( const ChatWindowModels& ) = delete;
  ChatWindowModels& operator=( const ChatWindowModels& ) = delete;

  [[nodiscard]] inline QQmlContext& context() noexcept;
  [[nodiscard]] inline ChatMessageListModel& messages() noexcept;

  /** @brief What a chat's message model needs beside Core, in the main window as in a chat's own. */
  static void prepareMessages( ChatMessageListModel& messages, AttachmentThumbnailCache& thumbnails, EmojiController& emoji );
  /** @brief Whom a group can invite: the ones invited as they are first, then in the Users list's order. */
  static void prepareGroupCandidates( PrefixFilterProxyModel& candidates, UserListModel& users );

private:
  ChatMessageListModel m_messages;
  PluginActionsModel m_pluginActions;
  PrefixFilterProxyModel m_groupCandidates;
  RecipientListModel m_recipients;
  ChatArchiveEntryModel m_archiveEntries;
  QQmlContext m_context; // last: gone before the models it names
};

inline QQmlContext& ChatWindowModels::context() noexcept { return m_context; }
inline ChatMessageListModel& ChatWindowModels::messages() noexcept { return m_messages; }

#endif // MM_CHATWINDOWMODELS_H
