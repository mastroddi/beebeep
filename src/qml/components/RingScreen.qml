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

// A ring on a phone (RingController::ringFullScreen): a
// page over everything, as a phone's own incoming call -- in one column,
// who rings, big, then the mode's icon, its name, "Ringing" with its
// breathing dots, and at the bottom two round buttons with their words
// under them: Decline on the left, outlined in dangerColor with the
// handset put down (never a filled red block), Answer on the right,
// filled, with the mode's icon. **Turned** (a phone on its side, too low
// for the column), who rings sits beside the words, smaller, and the
// buttons stay on screen. Nothing under it can be touched, reached by Tab
// or by a screen reader while it shows (Shell.qml hides it), and Back does
// not take it away: a ring is answered or declined, or it ends.
// RingController decides when it shows and every word; this only draws
// them. Announced assertively as it appears; a focus scope whose Tab goes
// Decline, Answer and round again; the keyboard's focus goes back where
// it was when it goes.
FocusScope
{
  id: ring_screen

  /** RingController::ringing(): who rings and the words. */
  property var ring: ({})

  signal answered()
  signal declined()

  property Item focusBefore: null
  /** Too low for the column (a turned phone): who beside the words. */
  readonly property bool compact: height < 560 && width > height

  focus: visible
  Accessible.role: Accessible.Dialog
  Accessible.name: ring.text || ""

  onVisibleChanged:
  {
    if( visible )
    {
      ring_screen.focusBefore = ring_screen.Window.activeFocusItem
      decline_column.button.forceActiveFocus( Qt.OtherFocusReason ) // inside the scope: Tab goes round its two buttons
      if( ring_screen.Accessible.name.length > 0 )
        ring_screen.Accessible.announce( ring_screen.Accessible.name, Accessible.Assertive )
    }
    else if( ring_screen.focusBefore )
    {
      // Once what lies under it shows again: hidden, it could not take the focus back.
      const before = ring_screen.focusBefore
      ring_screen.focusBefore = null
      Qt.callLater( () => { if( before && before.visible ) before.forceActiveFocus() } )
    }
  }
  Keys.onBackPressed: ( event ) => { event.accepted = true }
  Keys.onEscapePressed: ( event ) => { event.accepted = true }

  Rectangle
  {
    anchors.fill: parent
    color: theme.backgroundColor
  }

  // Every touch, click and wheel stops here: the screens under it wait.
  MouseArea
  {
    anchors.fill: parent
    acceptedButtons: Qt.AllButtons
    hoverEnabled: true
    onWheel: ( wheel ) => { wheel.accepted = true }
  }

  ColumnLayout
  {
    anchors.fill: parent
    anchors.topMargin: ( ring_screen.compact ? 16 : 48 ) + ring_screen.SafeArea.margins.top
    anchors.bottomMargin: ( ring_screen.compact ? 16 : 48 ) + ring_screen.SafeArea.margins.bottom
    anchors.leftMargin: 24 + ring_screen.SafeArea.margins.left
    anchors.rightMargin: 24 + ring_screen.SafeArea.margins.right
    spacing: 12

    // Who: the avatar over the words, or beside them on a turned phone.
    GridLayout
    {
      Layout.alignment: Qt.AlignHCenter
      Layout.fillWidth: false
      columns: ring_screen.compact ? 2 : 1
      columnSpacing: 24
      rowSpacing: 12

      AvatarImage
      {
        readonly property int side: ring_screen.compact ? theme.avatarListSize * 2 : theme.avatarProfileSize
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: side
        Layout.preferredHeight: side
        userId: ring_screen.ring.callerId || 0
        displayName: ring_screen.ring.callerName || ""
        colorHex: ring_screen.ring.colorHex || ""
        avatarVersion: ring_screen.ring.avatarVersion || 0
      }

      // The name, the mode's icon alone on its line, its name, the state: one column.
      ColumnLayout
      {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: ring_screen.compact ? 0 : 12
        spacing: 12

        PlainLabel
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.maximumWidth: ring_screen.compact ? 320 : ring_screen.width - 48
          horizontalAlignment: Text.AlignHCenter
          text: ring_screen.ring.callerName || ""
          wrapMode: Text.Wrap
          maximumLineCount: 2
          elide: Text.ElideRight
          font.pointSize: theme.fontSizeTitle
          font.weight: Font.DemiBold
          color: theme.textPrimaryColor
          Accessible.ignored: true
        }

        Icon
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.topMargin: 4
          name: ring_screen.ring.iconName ? ring_screen.ring.iconName : "ball"
          size: 28
          color: theme.accentColor
        }

        PlainLabel
        {
          Layout.alignment: Qt.AlignHCenter
          text: ring_screen.ring.modeName || ""
          color: theme.textSecondaryColor
          Accessible.ignored: true
        }

        Row
        {
          Layout.alignment: Qt.AlignHCenter

          PlainLabel
          {
            id: state_label
            text: ring_screen.ring.stateText || ""
            color: theme.accentColor
            Accessible.ignored: true
          }

          BreathingDots
          {
            font: state_label.font
            color: theme.accentColor
          }
        }
      }
    }

    Item { Layout.fillHeight: true }

    RowLayout
    {
      Layout.fillWidth: true
      Layout.maximumWidth: 420
      Layout.alignment: Qt.AlignHCenter
      Layout.leftMargin: 24
      Layout.rightMargin: 24

      CallButton
      {
        id: decline_column
        objectName: "ringScreenDecline"
        danger: true
        tabTarget: answer_column.button
        iconName: "phone-off"
        text: qsTr( "Decline" )
        onClicked: ring_screen.declined()
      }

      Item { Layout.fillWidth: true }

      CallButton
      {
        id: answer_column
        objectName: "ringScreenAnswer"
        filled: true
        tabTarget: decline_column.button
        iconName: ring_screen.ring.iconName ? ring_screen.ring.iconName : "ball"
        text: qsTr( "Answer" )
        onClicked: ring_screen.answered()
      }
    }
  }
}
