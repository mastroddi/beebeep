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

// The search pill under a screen header: a magnifier, a placeholder, on
// a theme.backgroundColor pill that sits back from the header it lives
// in, outlined as every input field even without the focus: over a list's
// ground, the same backgroundColor, the pill alone would not read as a
// field. A plain TextField underneath, so keyboard/IME/selection behavior
// is the platform style's own -- only the background and the leading
// icon are ours. While it holds text, a cross at its end empties it (as
// 5.x's had), the focus left in the field to type again.
// **Deliberately out of the Tab order**: the field keeps the keyboard
// (select all and delete, or Escape where the field closes), and a screen
// reader still finds the cross by its name.
// enter: each use of SearchField says what Enter does
TextField
{
  id: search_field

  // The page stays in sight on Android, as ManyLineField's; a use that sets its own hints keeps this one among them.
  inputMethodHints: Qt.ImhNoFullscreen

  implicitHeight: 40
  leftPadding: 40
  rightPadding: clear_button.visible ? clear_button.width : 12
  color: theme.textPrimaryColor
  placeholderTextColor: theme.textSecondaryColor
  selectByMouse: true

  background: Rectangle
  {
    radius: 12
    color: theme.backgroundColor
    border.width: 1
    border.color: search_field.activeFocus ? theme.accentColor : theme.inputBorderColor
  }

  Icon
  {
    name: "search"
    size: 20
    color: theme.textSecondaryColor
    anchors.left: parent.left
    anchors.leftMargin: 12
    anchors.verticalCenter: parent.verticalCenter
  }

  IconButton
  {
    id: clear_button
    objectName: "searchClearButton"
    name: "close"
    subtle: true
    tabStop: false
    // The word the date picker already has translated, everywhere.
    text: qsTranslate( "DatePicker", "Clear" )
    visible: search_field.text.length > 0 && !search_field.readOnly
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    onClicked:
    {
      search_field.clear()
      search_field.forceActiveFocus()
    }
  }
}
