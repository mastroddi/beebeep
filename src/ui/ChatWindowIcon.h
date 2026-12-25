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

#ifndef MM_CHATWINDOWICON_H
#define MM_CHATWINDOWICON_H

#include <QIcon>
#include <QImage>
#include <QString>

#include <functional>

/**
 * @brief Draws the icon of a chat's own window: the chat's picture as everywhere else in BeeBEEP, with a dot while messages are unread.
 *
 * In the taskbar the windows of one program differ by it, and by their
 * titles. **A dot, not a number**: the count of one chat is in its row, the
 * total on BeeBEEP's own badge, and two digits on a face at 16 px hide the
 * face. **Never the colour alone**: the dot is a shape cut out of the
 * picture, there or not there, and keeps its colour on a grey one. Grey is
 * the lists' own sign of who is offline, which the chat's header says in
 * words too. macOS shows no icon for a window.
 */
namespace ChatWindowIcon
{

/** @brief The sides drawn, so a title bar, a taskbar and a switcher at any scale each pick one. */
inline constexpr int c_sides[] = { 16, 20, 24, 32, 40, 48, 64, 128 };

/** @brief picture without its colours, its transparency kept. */
[[nodiscard]] QImage inGrey( QImage picture );

/** @brief avatar with the dot in its lower right corner, as the tray's badge. */
[[nodiscard]] QImage withDot( QImage avatar );

/** @brief The icon, avatar_at( side ) drawn at every side of c_sides, in grey when asked, the dot over it; null when it gives none. */
[[nodiscard]] QIcon make( const std::function<QImage( int side )>& avatar_at, bool grey, bool unread );

} // namespace ChatWindowIcon

#endif // MM_CHATWINDOWICON_H
