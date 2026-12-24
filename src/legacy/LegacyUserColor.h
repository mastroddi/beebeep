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


#ifndef MM_LEGACYUSERCOLOR_H
#define MM_LEGACYUSERCOLOR_H

#include <QString>
#include <QUuid>

/**
 * @namespace LegacyUserColor
 * @brief The colour a BeeBEEP 5.x user is shown in here, from the one their client sends or saved.
 *
 * A 5.x user's colour paints their name in our bubbles and their avatar's
 * circle, in a light and a dark theme alike. Black is what a 5.x client
 * gives a user who never chose one (the old `User`'s own default), and
 * black or white is unreadable on one of our two themes.
 *
 * **Deliberately never a grey for either**: an offline person's picture is
 * grey, so a grey circle says "offline" of somebody who is online. Black and
 * white become a colour of our palette, the same for the same person on
 * every start and on every device that knows them by this uuid; so does
 * ColorPalette::c_middleGrey, which an earlier version showed them in and saved. Any other
 * colour passes unchanged. Applied where a 5.x colour comes in: the HELLO,
 * the VCard and the contacts imported from a 5.x installation; the local
 * user's own black or white is not imported at all, so their BeeBEEP 6
 * colour stays.
 */
namespace LegacyUserColor
{

/**
 * @brief Whether a 5.x colour is black or white: never chosen (black is the old default), unreadable on one theme.
 * @param legacy_color What the old client sent or saved; an empty or unreadable one is neither.
 */
[[nodiscard]] bool isBlackOrWhite( const QString& legacy_color );

/**
 * @brief The colour to show for a 5.x user's own.
 * @param legacy_color What the old client sent or saved ("#000000", "black", ...).
 * @param user_uuid Whose it is: what their palette colour is folded from.
 * @return ColorPalette::neverGreyForUuid() for black, white and the middle grey, legacy_color unchanged otherwise (an empty or unreadable one too).
 */
[[nodiscard]] QString shown( const QString& legacy_color, const QUuid& user_uuid );

}

#endif // MM_LEGACYUSERCOLOR_H
