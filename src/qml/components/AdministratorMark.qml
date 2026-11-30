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

// The administrator's mark on a row that beebeep.rc sets (SettingsRow,
// ChoiceRow, each by its lockedByAdministrator): an icon in place of a
// caption, and "Set by your administrator." beside it on a hover (a
// computer) or for a few seconds after a tap on the row (a phone, as
// Android's "disabled by admin"). The row owns the hover and the tap and
// tells the mark; a screen reader reads the words in the row's
// description (explanation), never the icon. **One place** for the icon,
// its words and how long they stay, whichever row carries it.
Icon // named: not read -- the row says the words in its description
{
  id: administrator_mark

  /** The row is hovered: the words show while it is. */
  property bool hovered: false
  /** The words are shown now: hovered, or tapped a moment ago. */
  readonly property bool explanationShown: visible && ( hovered || shown_after_tap.running )
  //: A row of Settings that beebeep.rc sets: shown on a hover or a tap on the row, and read by a screen reader.
  readonly property string explanation: qsTr( "Set by your administrator." )

  /** Shows the words for a few seconds: a tap's way, and the keyboard's. */
  function show()
  {
    shown_after_tap.restart()
  }

  objectName: "administratorIcon"
  name: "administrator"
  size: 24
  color: theme.textSecondaryColor
  Accessible.ignored: true

  Timer
  {
    id: shown_after_tap
    interval: 4000
  }

  PlainToolTip
  {
    objectName: "administratorNote"
    visible: administrator_mark.explanationShown
    delay: shown_after_tap.running ? 0 : 600
    plainText: administrator_mark.explanation
  }
}
