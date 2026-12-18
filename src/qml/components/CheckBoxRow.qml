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

// A checkbox with its words beside it and, under them, what they leave
// unsaid: for a choice inside a dialog. The whole row ticks it, words
// included, and the words wrap: a style's own CheckBox keeps its text on
// one line, cut at the dialog's edge in a longer language.
//
// **The box is ours, not the style's**: Fusion draws it in the palette's own
// greys, hardly seen on a dark card. It stands level with the card's words,
// at the row's leading edge; the room beside it is the row's, which ticks it.
//
// The box alone takes the focus; it says the words as its name and the notes
// as its description, so the labels are read once.
RowLayout
{
  id: check_box_row

  property string text
  /** One sentence per line under the words, in order; an empty one is not there. */
  property var notes: []
  property alias checked: check_box.checked
  /** The box itself, for a test. */
  readonly property alias box: check_box

  readonly property var shownNotes: notes.filter( note => note.length > 0 )

  spacing: 0

  CheckBox
  {
    id: check_box
    objectName: "checkBoxRowBox"
    Layout.alignment: Qt.AlignTop
    Layout.preferredWidth: indicator.width + 12 // the gap before the words: a tap there ticks too
    Layout.minimumHeight: theme.touchTargetSize
    padding: 0

    indicator: Rectangle
    {
      width: 20
      height: 20
      x: check_box.mirrored ? check_box.width - width : 0
      y: ( check_box.height - height ) / 2
      radius: 4
      color: check_box.checked ? theme.accentColor : "transparent"
      border.width: check_box.visualFocus ? 3 : 2
      border.color: check_box.visualFocus ? theme.textPrimaryColor : check_box.checked ? theme.accentColor : theme.textSecondaryColor

      Icon
      {
        anchors.centerIn: parent
        visible: check_box.checked
        size: 14
        name: "check"
        color: theme.textOnAccentColor
        Accessible.ignored: true
      }
    }

    Accessible.name: check_box_row.text
    Accessible.description: check_box_row.shownNotes.join( " " )
  }

  ColumnLayout
  {
    Layout.fillWidth: true
    Layout.alignment: Qt.AlignTop
    // The first line level with the box, whose height is the finger's.
    Layout.topMargin: Math.max( 0, ( theme.touchTargetSize - words.lineHeightOfOne ) / 2 )
    spacing: 2

    PlainLabel
    {
      id: words
      readonly property real lineHeightOfOne: lineCount > 0 ? contentHeight / lineCount : 0
      Layout.fillWidth: true
      text: check_box_row.text
      horizontalAlignment: Text.AlignLeft
      wrapMode: Text.Wrap
      Accessible.ignored: true
    }

    Repeater
    {
      model: check_box_row.shownNotes

      PlainLabel
      {
        required property string modelData

        objectName: "checkBoxRowNote"
        Layout.fillWidth: true
        text: modelData
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        Accessible.ignored: true
      }
    }

    TapHandler { onTapped: check_box.toggle() }
  }
}
