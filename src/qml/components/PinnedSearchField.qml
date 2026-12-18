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

import QtQuick
// Deliberately no QtQuick.Controls here: its own SearchField (Qt 6.10) would
// win over ours, SearchField.qml of this folder.

// A list's search field that stays in sight over the list, on a computer
// unless its person turned "Always show the search field" off: a row of the
// screen's header, so nothing the list does moves it. The other way, the
// field that comes when the list needs it, is ListSearchHeader.qml: one of
// the two at a time, the same typing, Ctrl+F and Escape for both. Escape
// empties it and goes back to the list; the field stays.
// enter: nothing to press: the list filters as it is typed
SearchField
{
  id: pinned_search_field

  /** The ListView this field filters: where Escape takes the keyboard back. */
  required property var list
  /** Whether this is the list's search: a computer, with the switch on. */
  readonly property bool pinned: listSearch.alwaysShown && !formFactor.isTouch

  visible: pinned
  // Turned off with a word in it: a filter is never left in force out of sight.
  onPinnedChanged: if( !pinned ) clear()

  /** The keyboard into the field, first_text typed at its cursor. */
  function reveal( first_text )
  {
    if( first_text && first_text.length > 0 )
      pinned_search_field.insert( pinned_search_field.cursorPosition, first_text )
    pinned_search_field.forceActiveFocus()
  }

  Keys.onEscapePressed:
  {
    pinned_search_field.clear()
    pinned_search_field.list.forceActiveFocus()
  }
}
