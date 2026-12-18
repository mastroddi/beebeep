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

// The small bar by the taskbar's clock while new messages wait and BeeBEEP
// is not in front (NewMessagesBarController decides when and where): how
// many they are, and a cross. A click opens the chat of the newest one in
// BeeBEEP's window. A window of its own, above the others, and **never with
// the keyboard**: it is shown without being activated.
// **Nothing of a message on it, nor who wrote it**: it stays in sight of
// whoever passes by, as long as the messages wait.
// Created by Main.qml's Loader, gone once there is nothing to say. A screen
// reader hears it once as it appears; from the keyboard the chat is reached
// in BeeBEEP's own window.
ThemedWindow
{
  id: new_messages_bar

  /** How many wait. */
  property int count: 0
  //: On the small bar by the taskbar's clock, and said by a screen reader.
  readonly property string countText: qsTr( "%n new message(s)", "", count )

  signal opened()
  signal dismissed()

  flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
  transientParent: null // never minimized with the main window, never tied to it
  color: theme.surfaceColor
  title: countText
  palette.window: theme.surfaceColor

  // As large as its words, known once laid out -- set, never bound: the window system's own resize would break a
  // binding --, then placed again so it keeps to its corner.
  readonly property size wanted: Qt.size( Math.ceil( bar_row.implicitWidth ), Math.ceil( bar_row.implicitHeight ) )
  function fitAndPlace()
  {
    new_messages_bar.width = new_messages_bar.wanted.width
    new_messages_bar.height = new_messages_bar.wanted.height
    newMessagesBar.place( new_messages_bar )
  }
  onWantedChanged: fitAndPlace()
  Connections
  {
    target: newMessagesBar
    function onPlaceOutdated() { new_messages_bar.fitAndPlace() }
  }
  Component.onCompleted:
  {
    keyboardAvoider.targetWindow = null // no focus is ever in here to keep in sight
    fitAndPlace()
    new_messages_bar.show()
    open_button.Accessible.announce( new_messages_bar.countText, Accessible.Polite )
  }

  Rectangle
  {
    anchors.fill: parent
    color: theme.infoBannerColor
    border.width: 1
    border.color: theme.infoBannerBorderColor
  }

  RowLayout
  {
    id: bar_row
    anchors.fill: parent
    spacing: 0

    AbstractButton
    {
      id: open_button
      objectName: "newMessagesBarOpen"
      Layout.fillWidth: true
      Layout.fillHeight: true
      focusPolicy: Qt.NoFocus
      leftPadding: 12
      rightPadding: 4
      topPadding: 8
      bottomPadding: 8
      Accessible.role: Accessible.Button
      Accessible.name: new_messages_bar.countText
      Accessible.onPressAction: open_button.clicked()
      onClicked: new_messages_bar.opened()

      contentItem: RowLayout
      {
        spacing: 8

        Icon
        {
          name: "chat"
          size: 18
          color: theme.accentColor
          Accessible.ignored: true
        }

        PlainLabel
        {
          Layout.fillWidth: true
          text: new_messages_bar.countText // fits: the window is as wide as it
          font.weight: Font.DemiBold
          font.underline: open_button.hovered
          color: theme.textPrimaryColor
          Accessible.ignored: true
        }
      }

      HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    IconButton
    {
      objectName: "newMessagesBarDismiss"
      Layout.preferredWidth: 36
      Layout.preferredHeight: 36
      subtle: true
      focusPolicy: Qt.NoFocus
      name: "close"
      //: Puts the small bar by the taskbar's clock away; nothing is read.
      text: qsTr( "Close" )
      hoverWordShown: false // the bar is too low for a word over it
      onClicked: new_messages_bar.dismissed()
    }
  }
}
