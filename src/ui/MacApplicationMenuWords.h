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


#ifndef MM_MACAPPLICATIONMENUWORDS_H
#define MM_MACAPPLICATIONMENUWORDS_H

#include <QList>

#include <utility>

/**
 * @brief The words Qt's macOS menu bar asks in its own two translation contexts, kept in BeeBEEP's .ts files.
 *
 * Qt Quick's native menu items always take Qt's text heuristic: Qt moves an item into the application menu when its
 * text starts with an English word ("Setting", "Quit", "About") or with Qt's translation of that word in the context
 * "QCocoaMenuItem", and titles the application menu's own items from the context "MAC_APPLICATION_MENU". **Deliberately
 * BeeBEEP's own files, never Qt's qtbase translations**: Qt has none for eight of BeeBEEP's languages, and these are
 * ten words a translator already has beside the menu's own. A .ts entry fills "Setting" with the start of the
 * language's own Settings item, and the application menu's words with macOS's own, so the menu reads like every other
 * Mac application's.
 */
namespace MacApplicationMenuWords
{

/** @brief Every word, as its context and its source text: what lupdate keeps in each .ts and the tests read back. */
[[nodiscard]] const QList<std::pair<const char*, const char*>>& all();

} // namespace MacApplicationMenuWords

#endif // MM_MACAPPLICATIONMENUWORDS_H
