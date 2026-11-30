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

#ifndef MM_KEYBOARDTABFOCUS_H
#define MM_KEYBOARDTABFOCUS_H

/**
 * @brief Makes Tab reach every control -- buttons, switches, the date wheels -- not only the text fields.
 *
 * Qt Quick takes a control into the Tab chain by the platform's
 * `QStyleHints::tabFocusBehavior()`. On macOS, with the system's "Keyboard
 * navigation" off (its default), that is text controls only: Tab jumps from
 * field to field and never reaches a field's eye, a copy button or a switch.
 *
 * **Deliberately not the system's setting**: BeeBEEP's controls always take
 * Tab, on every platform, the iPad with a keyboard included -- a person who
 * never found that setting still reaches everything by keyboard, in the
 * order the eye reads it. Nothing is lost for one who turned it on.
 *
 * Call it once, right after the application object exists (the style hints
 * live in it) and before the first QML engine loads a control. The ui test
 * runner calls it too, so its focus tests see the application's behaviour.
 */
void applyTabFocusToAllControls();

#endif // MM_KEYBOARDTABFOCUS_H
