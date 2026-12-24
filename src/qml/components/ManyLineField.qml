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
import QtQuick.Controls

// A field of many lines that the keyboard walks through as any other: Tab
// goes to the next control, Shift+Tab to the one before, the text and the
// caret left as they are. **Deliberately not the TextArea's own way**,
// where both write a tab: whoever moves with the keyboard could get in and
// never out. A tab in a text that is pasted stays; Ctrl+Tab and
// Ctrl+Shift+Tab are not the field's.
//
// **One place for it**: every field of many lines is this one, but where a
// tab is part of what is written (code), which is a TextArea and says so.
TextArea
{
  id: many_line_field

  // On Android, a phone on its side: the page stays in sight, no editor of the keyboard's own over the whole screen. A
  // request, which a keyboard may ignore; a use that sets its own hints keeps this one among them.
  inputMethodHints: Qt.ImhNoFullscreen

  /** A list of suggestions is open over the field: Tab picks from it (tabPicked()). Shift+Tab leaves the field all the same. */
  property bool tabPicks: false

  /** Tab was pressed while tabPicks. */
  signal tabPicked()

  function leave( forward )
  {
    const next = many_line_field.nextItemInFocusChain( forward )
    if( next )
      next.forceActiveFocus( forward ? Qt.TabFocusReason : Qt.BacktabFocusReason )
  }

  // Some keyboards send Shift+Tab as a key of its own (Backtab), others as Tab with Shift.
  function onTab( event, backwards )
  {
    event.accepted = ( event.modifiers & ( Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier ) ) === 0
    if( !event.accepted )
      return
    if( many_line_field.tabPicks && !backwards )
      many_line_field.tabPicked()
    else
      many_line_field.leave( !backwards )
  }

  Keys.onTabPressed: ( event ) => many_line_field.onTab( event, ( event.modifiers & Qt.ShiftModifier ) !== 0 )
  Keys.onBacktabPressed: ( event ) => many_line_field.onTab( event, true )
}
