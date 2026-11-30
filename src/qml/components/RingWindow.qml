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
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A ring on a computer while BeeBEEP's window is not active -- another
// program in front, minimized, in the tray (RingController::ringWindowShown):
// a small window of its own at the bottom right of the
// screen, near the system's notifications (on Windows above their column,
// RingController::placeRingWindow()), always on top and **never
// taking the keyboard** from whatever the person is typing (shown without
// being activated). It replaces the desktop notification a ring had, and
// follows its rule: none with the notifications off or the system quiet.
// An answer brings BeeBEEP's window forward, where the call runs. Who rings, the mode, "Ringing" with its
// breathing dots, then Decline -- outlined in dangerColor with the handset
// put down, never a filled red block -- and Answer, filled, with the
// mode's icon: the same buttons as the strip's, a full target each.
// Created by Main.qml's Loader while it rings, gone with the ring. A
// screen reader hears it as an alert, announced as it appears (the strip
// is then silent); the keyboard reaches the strip in
// BeeBEEP's own window, since this one never takes the focus.
ThemedWindow
{
  id: ring_window

  /** RingController::ringing(): who rings and the words. */
  property var ring: ({})
  /** The main window: the ring window shows on its screen. */
  property Window mainWindow

  signal answered()
  signal declined()

  /** A button is pressed: RingController keeps the window until it is let go (a click may make BeeBEEP active first). */
  readonly property bool held: decline_button.pressed || answer_button.pressed

  width: 360
  height: 140
  flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
  transientParent: null // never minimized with the main window, never tied to it
  color: theme.surfaceColor
  title: ring.title || ""

  // The theme's palette is ThemedWindow's; the ring's card is the surface's colour.
  palette.window: theme.surfaceColor

  // As tall as its content, known once laid out -- set, never bound: the window system's own resize would break a
  // binding --, then placed again so its bottom keeps its margin.
  readonly property int contentHeight: Math.ceil( window_content.implicitHeight )
  function fitAndPlace()
  {
    if( ring_window.contentHeight > 0 )
      ring_window.height = ring_window.contentHeight
    ringController.placeRingWindow( ring_window, ring_window.mainWindow )
  }
  onContentHeightChanged: fitAndPlace()
  Component.onCompleted:
  {
    fitAndPlace()
    ring_window.show()
    // Said here, never by the strip in the main window, which is not active now (Shell.qml's): one announcement a ring.
    if( window_content.Accessible.name.length > 0 )
      window_content.Accessible.announce( window_content.Accessible.name, Accessible.Assertive )
  }

  Rectangle
  {
    id: window_content
    anchors.fill: parent
    implicitHeight: content_layout.implicitHeight + 28
    color: theme.surfaceColor
    border.width: 1
    border.color: theme.infoBannerBorderColor
    Accessible.role: Accessible.AlertMessage
    Accessible.name: ring_window.ring.text || ""

    ColumnLayout
    {
      id: content_layout
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.margins: 14
      spacing: 12

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 12

        AvatarImage
        {
          Layout.preferredWidth: theme.avatarHeaderSize
          Layout.preferredHeight: theme.avatarHeaderSize
          userId: ring_window.ring.callerId || 0
          displayName: ring_window.ring.callerName || ""
          colorHex: ring_window.ring.colorHex || ""
          avatarVersion: ring_window.ring.avatarVersion || 0
        }

        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 2

          PlainLabel
          {
            Layout.fillWidth: true
            text: ring_window.ring.callerName || ""
            elide: Text.ElideRight
            font.weight: Font.DemiBold
            color: theme.textPrimaryColor
            Accessible.ignored: true
          }

          Row
          {
            Layout.fillWidth: true
            spacing: 0

            Icon
            {
              anchors.verticalCenter: parent.verticalCenter
              name: ring_window.ring.iconName ? ring_window.ring.iconName : "ball"
              size: 14
              color: theme.accentColor
            }

            Item { width: 5; height: 1 }

            PlainLabel
            {
              id: state_label
              //: The ring window's line: the mode ("Voice call"), then the state ("Ringing") with its breathing dots.
              text: qsTr( "%1 · %2" ).arg( ring_window.ring.modeName || "" ).arg( ring_window.ring.stateText || "" )
              width: Math.min( implicitWidth, Math.max( 0, parent.width - x - ring_dots.width ) )
              elide: Text.ElideRight
              font.pointSize: theme.fontSizeCaption
              color: theme.accentColor
              Accessible.ignored: true
            }

            BreathingDots
            {
              id: ring_dots
              font: state_label.font
              color: theme.accentColor
            }
          }
        }
      }

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 8

        ActionButton
        {
          id: decline_button
          objectName: "ringWindowDecline"
          wide: true
          kind: "danger"
          Layout.fillWidth: true
          Layout.preferredWidth: 1
          text: qsTr( "Decline" )
          iconName: "phone-off"
          onClicked: ring_window.declined()
        }

        ActionButton
        {
          id: answer_button
          objectName: "ringWindowAnswer"
          wide: true
          kind: "filled"
          Layout.fillWidth: true
          Layout.preferredWidth: 1
          text: qsTr( "Answer" )
          iconName: ring_window.ring.iconName ? ring_window.ring.iconName : "ball"
          onClicked: ring_window.answered()
        }
      }
    }
  }
}
