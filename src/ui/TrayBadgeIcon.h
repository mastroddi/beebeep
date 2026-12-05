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

#ifndef MM_TRAYBADGEICON_H
#define MM_TRAYBADGEICON_H

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QString>

/**
 * @brief Draws the tray icon with what waits: the unread count, or "!" for BeeBEEP's own notice, in a red disk.
 *
 * Telegram Desktop's tray: a disk in the lower right corner, white digits,
 * "99+" past 99 (the exact number in the tooltip). **Drawn, not a status
 * of the shell**: Qt's QSystemTrayIcon has no attention status on Linux
 * and no overlay on Windows' notification area, and a drawn icon is one
 * path on every tray. **Never the colour alone**: the disk always holds a
 * digit or "!", and the tooltip says it in words.
 */
namespace TrayBadgeIcon
{

/** @brief The tray is not themed: the light theme's dangerColor, white digits on it at about 5.5:1. */
inline const QColor c_diskColor{ 0xBE, 0x39, 0x39 };

/** @brief The sides drawn, so every tray (16 px at 100 %, 32 at 200 %, a Linux panel's 22 or 24...) picks one, never a scaled one. */
inline constexpr int c_sides[] = { 16, 20, 22, 24, 32, 40, 48, 64 };

/**
 * @return What the disk says: empty for nothing (count 0, no attention), "1" to "99", "99+", or "!" for the attention state with no count.
 *
 * **The number wins over "!"**: a count says something waits; the window's own bar says what BeeBEEP's notice is.
 */
[[nodiscard]] QString label( int count, bool attention );

/** @brief Below this side (16 and 20 px: 100 and 125 %) the small form: a bigger disk, two digits in a pill as wide as the icon. */
inline constexpr int c_smallFormBelow = 24;

/**
 * @return What the disk shows of label at side: label itself, except "+" alone for "99+" in the small form.
 *
 * **"+" alone, never "99" or "9+"**: "99+" cannot be read at 16 px, "99"
 * would be a wrong value and "9+" reads as a drop from 99; the tooltip
 * keeps the exact number.
 */
[[nodiscard]] QString shownText( const QString& label, int side );

/**
 * @return The disk's font: bold, pixel_size px, **never subpixel antialiased**.
 *
 * ClearType's colour fringes suit an LCD's stripes, not an icon the shell
 * composites: on the Windows platform they turned 16 px digits pink and
 * orange at the edges. The strategy alone did not stop them there, which
 * is why draw() fills the label as a path; the font still says what the
 * label must never be, should anything draw it as text.
 */
[[nodiscard]] QFont labelFont( int pixel_size );

/** @brief base drawn at side x side with label in its disk; label empty draws base alone. */
[[nodiscard]] QImage draw( const QIcon& base, int side, const QString& label );

/** @brief base with label at every side of c_sides; label empty returns base itself. */
[[nodiscard]] QIcon make( const QIcon& base, const QString& label );

} // namespace TrayBadgeIcon

#endif // MM_TRAYBADGEICON_H
