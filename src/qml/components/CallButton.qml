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

// A call's round button with its word under it, 72 px, as a phone's own
// call screen draws them: the ring's page (Answer, Decline) and the call's
// window (Mute, Hold, Hang up). Three looks -- `filled` in the accent (the
// action that goes on: Answer), `danger` outlined in dangerColor, never a
// filled red block (Decline, Hang up), and plain, outlined in the text's
// colour (a switch: Mute, Hold), filled in the soft accent while checked.
// The word always says the action and a checked switch tells a screen
// reader its state: never the colour or the icon alone.
ColumnLayout
{
  id: call_button_column

  property alias text: call_button.text
  property alias button: call_button
  property alias checkable: call_button.checkable
  property alias checked: call_button.checked
  property string iconName
  property bool filled: false
  property bool danger: false
  /** The next and previous buttons for Tab and Shift+Tab, when the page keeps Tab inside itself. */
  property Item tabTarget: null
  property Item backtabTarget: tabTarget
  signal clicked()
  spacing: 8

  AbstractButton
  {
    id: call_button
    objectName: call_button_column.objectName + "Round"
    Layout.alignment: Qt.AlignHCenter
    implicitWidth: 72
    implicitHeight: 72
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    display: AbstractButton.IconOnly
    KeyNavigation.tab: call_button_column.tabTarget
    KeyNavigation.backtab: call_button_column.backtabTarget
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.checkable: checkable
    Accessible.checked: checked
    onClicked: call_button_column.clicked()

    readonly property color tint: call_button_column.danger ? theme.dangerColor : theme.textPrimaryColor

    contentItem: Item
    {
      Icon
      {
        anchors.centerIn: parent
        name: call_button_column.iconName
        size: 32
        color: call_button_column.filled ? theme.textOnAccentColor : call_button.tint
      }
    }

    background: Rectangle
    {
      radius: width / 2
      color: call_button_column.filled
        ? ( call_button.down ? theme.accentStrongColor : theme.accentColor )
        : call_button.down ? Qt.alpha( call_button.tint, 0.16 )
        : call_button.checked ? theme.accentSoftColor
        : call_button.hovered ? Qt.alpha( call_button.tint, 0.08 ) : "transparent"
      border.width: call_button.visualFocus ? 4 : call_button_column.filled ? 0 : 2
      border.color: call_button_column.filled ? theme.textPrimaryColor : call_button.tint
    }
  }

  // The word under the button: the action said, never the colour or the icon alone.
  PlainLabel
  {
    Layout.alignment: Qt.AlignHCenter
    text: call_button.text
    color: call_button_column.danger ? theme.dangerColor : theme.textPrimaryColor
    Accessible.ignored: true
  }
}
