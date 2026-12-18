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


#ifndef MM_DEFAULTCHATNAME_H
#define MM_DEFAULTCHATNAME_H

#include <QString>

/**
 * @namespace DefaultChatName
 * @brief The name of the room of whoever is online now (ID_DEFAULT_CHAT), in the one place every screen, message and log reads it from.
 *
 * **One translatable string**: the default group, the cap's and the
 * composer's refusals and every QML string that names the room take it
 * as `%1`, so renaming the room is this string and its translations.
 * The identifiers stay neutral ("default chat"): a name the user reads
 * never becomes a symbol of the code.
 */
namespace DefaultChatName
{

/** @brief The room's name, "BEEP" -- a name, the same in every language unless a translator has a reason to change it. */
[[nodiscard]] QString title();

/**
 * @brief The name with whom it writes to, "BEEP (Everyone)": the room's row in the list of chats and its conversation's header.
 *
 * **Deliberately only there**: "BEEP" alone did not tell who came from
 * BeeBEEP 5.x that it is the chat with all users. A sentence, a setting
 * and a notification keep title(), short.
 */
[[nodiscard]] QString titleWithAudience();

/** @brief The room's name as the logs and the console write it: English, untranslated. */
[[nodiscard]] QString englishTitle();

} // namespace DefaultChatName

#endif // MM_DEFAULTCHATNAME_H
