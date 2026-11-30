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

#ifndef MM_SMARTSTARTTAB_H
#define MM_SMARTSTARTTAB_H

#include <QString>

/**
 * @class SmartStartTab
 * @brief Decides the tab a cold start opens on: Users while there is nobody to write to and nothing to read, Chats otherwise.
 *
 * Users while no conversation other than BEEP holds a message, an
 * archived one included, and no 5.x history was imported; Chats from the
 * first start after one does, or once an archive of 5.x is there -- each
 * is a saved chat, something to read, under the Archive row on top. The
 * first run therefore reads: the welcome, Users searching -- where the
 * first person found appears. A stored Contact with no conversation is
 * still nobody written to: Users.
 *
 * **Deliberately unlike WhatsApp and Telegram**, which open the chat list
 * empty or not, by the author's explicit choice.
 *
 * **Deliberately from stored facts, never from the network**: discovery
 * takes half a second, so "nobody online" is true at every cold start,
 * and a tab that changed a moment later would change under the person's
 * finger. **Deliberately pure**: the caller states the fact once the
 * saved data has landed (AppController::startTab()); the Shell applies
 * the answer once, and never after anything else moved the tab (a
 * notification's chat, a tap). A phone brought back from the background
 * keeps its tab: only a cold start asks.
 */
class SmartStartTab
{
public:
  /**
   * @brief The key of the tab to open on, as Shell.qml's tab list names it: "users" or "chats".
   * @param has_conversation_beyond_default_chat A chat other than BEEP holds a message (archived ones too).
   * @param has_history_from_5x At least one 5.x archive is stored: what the Archive row shows.
   */
  [[nodiscard]] static QString choose( bool has_conversation_beyond_default_chat, bool has_history_from_5x );
};

#endif // MM_SMARTSTARTTAB_H
