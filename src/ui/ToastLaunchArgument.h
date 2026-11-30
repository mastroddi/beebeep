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

#ifndef MM_TOASTLAUNCHARGUMENT_H
#define MM_TOASTLAUNCHARGUMENT_H

#include "CoreTypes.h"

#include <QString>
#include <QUuid>

/**
 * @class ToastLaunchArgument
 * @brief The target a Windows toast carries back when clicked: the chat and the message, as `chat=<id>&message=<uuid>`.
 *
 * The chat is its groups-table row id, stable across runs; the message its
 * uuid. **Read as untrusted text**: a click may come from a toast an older
 * run or another version showed, so parse() accepts only a number other
 * than ID_INVALID for the chat and a valid uuid (or nothing) for the
 * message, ignores keys it does not know, and refuses anything else -- a
 * refused click opens nothing. A notice with no chat (a plugin's) carries
 * an empty argument: its click only raises the window.
 *
 * Plain Qt, compiled on every desktop platform, so every row is a test
 * anywhere.
 */
class ToastLaunchArgument
{
public:
  ToastLaunchArgument() = delete;

  /** @brief The argument for this target; empty when chat_id is ID_INVALID. */
  [[nodiscard]] static QString build( VNumber chat_id, const QUuid& message_uuid );

  /**
   * @brief Reads a clicked toast's argument.
   * @param argument The text Windows hands back.
   * @param p_chat_id Receives the chat, ID_INVALID for an empty argument.
   * @param p_message_uuid Receives the message, null when absent.
   * @return False for anything malformed: then nothing is to be opened.
   */
  [[nodiscard]] static bool parse( const QString& argument, VNumber* p_chat_id, QUuid* p_message_uuid );
};

#endif // MM_TOASTLAUNCHARGUMENT_H
