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

#ifndef MM_CHATWINDOWSERVICES_H
#define MM_CHATWINDOWSERVICES_H

class AttachmentThumbnailCache;
class ChatArchiveImageCache;
class ChatListModel;
class ChatWindowLayout;
class CoreClient;
class EmojiController;
class QQmlContext;
class UserListModel;
class VoicePlaybackController;

/**
 * @struct ChatWindowServices
 * @brief What every chat window shares with the main one, and its own models are built over. All must outlive the ChatWindows given them.
 */
struct ChatWindowServices
{
  CoreClient& client;
  QQmlContext& context; ///< The application's: a window's own context sits under it and hides five of its names.
  ChatListModel& chats;
  UserListModel& users;
  EmojiController& emoji;
  AttachmentThumbnailCache& thumbnails;
  ChatArchiveImageCache& archiveImages;
  VoicePlaybackController& voicePlayer;
  ChatWindowLayout& layout;
};

#endif // MM_CHATWINDOWSERVICES_H
