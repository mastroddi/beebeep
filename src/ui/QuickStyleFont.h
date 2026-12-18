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

#include <QtTypes>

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
 * them all, the popups included. Every other style is left as it is: with
 * no font of its own it reads the application's.
 *
 * What is already on the screen is followApplicationFontInOpenWindows()'s.
 *
 * Call it before the engine loads its first window (Qt makes the style's
 * theme at the first import of the controls, which this does through
 * `engine` when none came yet) and again whenever the application's font
 * changes.
 */
void followApplicationFontInQuickStyle( QQmlEngine& engine );

/**
 * @brief Makes every text already made, in each window and its closed popups, take the application's font anew where it says no size of its own.
 *
 * Qt reads that font as a text is made and never again, whatever the style:
 * a text size chosen while running would otherwise reach only the texts
 * bound to the theme's sizes, and the rows beside them at the next start.
 *
 * Call it after followApplicationFontInQuickStyle(), when the size changed.
 *
 * @param previous_points  The application's size before: a bare `Text` with
 *                         no size of its own is told by it from one whose
 *                         font came, already sized, from another item.
 */
void followApplicationFontInOpenWindows( qreal previous_points );

#endif // MM_QUICKSTYLEFONT_H
