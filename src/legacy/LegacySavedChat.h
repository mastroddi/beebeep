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

#ifndef MM_LEGACYSAVEDCHAT_H
#define MM_LEGACYSAVEDCHAT_H

#include <QString>

/**
 * @struct LegacySavedChat
 * @brief One chat of an old BeeBEEP 5.x `beebeep.dat`: its key and its text, both already decoded.
 *
 * The key is the name the old client kept the chat under: `* BeeBEEP Chat *`
 * for the chat with everyone, the peer's nickname for a private chat, the
 * group's name for a group. The text is the chat as the old client rendered
 * it, lines joined by `<br>`.
 */
struct LegacySavedChat
{
  QString key;
  QString text;
};

#endif // MM_LEGACYSAVEDCHAT_H
