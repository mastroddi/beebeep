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
#ifndef MM_CHATPREVIEWSOURCE_H
#define MM_CHATPREVIEWSOURCE_H

#include "CoreTypes.h"
#include "Group.h"
#include "PluginManifest.h"
#include "PluginSession.h"
#include "User.h"

#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class ChatPreviewSource
 * @brief What a message's one-line preview reads beyond the message: the users, a group by uuid, a plugin's manifest and a plugin session.
 *
 * The preview's words (the chat list, a notification, a quote) are the
 * same whoever asks; where the names come from is not. CoreChatPreviewSource
 * reads Core itself, for a caller still on Core's thread; a reader of the
 * published state answers from it.
 */
class ChatPreviewSource
{
public:
  virtual ~ChatPreviewSource() = default;

  /** @brief The user user_id names -- the local one for ID_LOCAL_USER -- or an invalid User. */
  [[nodiscard]] virtual User findUser( VNumber user_id ) const = 0;

  /** @brief The group group_uuid names, or an invalid Group. */
  [[nodiscard]] virtual Group findGroupByUuid( const QUuid& group_uuid ) const = 0;

  /** @brief The manifest of the plugin plugin_id names, or nothing when no such plugin is loaded. */
  [[nodiscard]] virtual std::optional<PluginManifest> findPluginManifest( const QString& plugin_id ) const = 0;

  /** @brief The plugin session session_id names, or an invalid one. */
  [[nodiscard]] virtual PluginSession findPluginSession( const QUuid& session_id ) const = 0;
};

#endif // MM_CHATPREVIEWSOURCE_H
