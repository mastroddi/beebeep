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

#ifndef MM_QUICKSTYLEFONT_H
#define MM_QUICKSTYLEFONT_H

class QQmlEngine;

/**
 * @brief Gives the controls of a style with a fixed font of its own the application's font: family and size.
 *
 * FluentWinUI3 gives every control one font, Segoe UI Variable at 14 px,
 * which a `Label` that sets no size takes in place of
 * `QGuiApplication::font()`: Windows' text size never reached it, and it
 * sat at 14 px beside the 9 points of a `Label` sized from the theme. Here
 * the style's own default font for every control becomes the
 * application's, so a plain `Label` follows the system as on the other
 * platforms, and the controls already in a window take it at once.
 * Material, Android's style, does the same with Roboto at 14 px for most
 * controls, so Android's font scale never reached a plain `Label` either.
 *
 * **Deliberately the style's default, not a font on each window**: the
 * windows are plain `Window`s, which hand their controls no font, and a
 * `Label` with no size of its own is the common case -- one place covers
 * them all, the popups included. Every other style is left as it is.
 *
 * **Deliberately the controls only, when the font changes while running**:
 * a control passes its font down to the `Label`s under it, but Qt offers no
 * way to make a `Label` with no control above it read the style again; it
 * takes the new font the next time it is made.
 *
 * Call it before the engine loads its first window (Qt makes the style's
 * theme at the first import of the controls, which this does through
 * `engine` when none came yet) and again whenever the application's font
 * changes.
 */
void followApplicationFontInQuickStyle( QQmlEngine& engine );

#endif // MM_QUICKSTYLEFONT_H
