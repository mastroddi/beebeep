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
#ifndef MM_SEARCHASKEDBY_H
#define MM_SEARCHASKEDBY_H

#include <QtGlobal>

/**
 * @brief Who started a search for users: the person, the console, or BeeBEEP by itself.
 *
 * **Only for the log**: the search runs the same whoever asked; the line
 * that opens a Bluetooth search names it, so a device's log tells a pull
 * down from a console command or a return to the front. Never on the wire
 * nor stored, so the values carry no compatibility promise; the trailing
 * NumSearchAskedBy bounds a walk.
 */
enum class SearchAskedBy : quint8
{
  Person = 0,    /**< A gesture in the interface: Search, a pull down, try again. */
  Console = 1,   /**< A console command. */
  Automatic = 2, /**< BeeBEEP by itself, e.g. coming back to the front. */
  NumSearchAskedBy
};

#endif // MM_SEARCHASKEDBY_H
