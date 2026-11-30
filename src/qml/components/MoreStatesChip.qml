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
import QtQuick.Layouts

// The "+N" beside the state shown on top of the window: N more states are
// in force, folded behind it (SmartTopBars). A tap, Enter, Space or a
// screen reader's press unfolds them all under it, and again folds them.
// The arrow says which way it goes, so the state is never said by colour
// alone; its name says what a press does. As tall as a finger around a
// smaller pill, as the filter pills.
AbstractButton
{
  id: more_states_chip

  /** The states folded behind the one shown. */
  property int count: 0
  property bool unfolded: false
  /** The banner's own text colour, legible on its ground. */
  property color foregroundColor: theme.textPrimaryColor

  readonly property real pillWidth: chip_row.implicitWidth + 16
  readonly property real pillHeight: Math.max( 26, Math.ceil( chip_row.implicitHeight ) + 6 )

  padding: 0
  focusPolicy: Qt.StrongFocus
  implicitWidth: Math.max( theme.touchTargetSize, pillWidth )
  implicitHeight: Math.max( theme.touchTargetSize, pillHeight )
  leftInset: ( width - pillWidth ) / 2
  rightInset: ( width - pillWidth ) / 2
  topInset: ( height - pillHeight ) / 2
  bottomInset: ( height - pillHeight ) / 2

  Accessible.role: Accessible.Button
  //: The chip beside the problem shown on top of the window, while it is folded: %n more problems are behind it.
  Accessible.name: unfolded ? qsTr( "Hide the other problems" ) : qsTr( "%n more problem(s)", "", count )
  Accessible.onPressAction: more_states_chip.clicked()
  Keys.onReturnPressed: more_states_chip.clicked()
  Keys.onEnterPressed: more_states_chip.clicked()

  background: Rectangle
  {
    radius: height / 2
    color: "transparent"
    border.width: more_states_chip.visualFocus ? 2 : 1
    border.color: more_states_chip.foregroundColor
  }

  contentItem: Item
  {
    implicitWidth: chip_row.implicitWidth
    implicitHeight: chip_row.implicitHeight

    RowLayout
    {
      id: chip_row
      anchors.centerIn: parent
      spacing: 2

      Label
      {
        textFormat: Text.PlainText
        text: "+" + more_states_chip.count // fits: a sign and a number, never translated
        color: more_states_chip.foregroundColor
        font.bold: true
        font.pointSize: theme.fontSizeCaption
        Accessible.ignored: true
      }

      Icon
      {
        name: more_states_chip.unfolded ? "chevron-up" : "chevron-down"
        size: 16
        color: more_states_chip.foregroundColor
        Accessible.ignored: true
      }
    }
  }

  PlainToolTip
  {
    parent: more_states_chip
    delay: 600
    visible: more_states_chip.hovered
    plainText: more_states_chip.Accessible.name
  }
}
