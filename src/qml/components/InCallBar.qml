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

// The bar on top of every screen while a session of a mode that rings
// runs here (Shell.qml, first of the top column): Mute, then who on one
// line and "Voice call in progress" with its breathing dots and the
// length on the next, then Hang up -- the same on a phone and on a
// computer, as a phone's own call bar. LiveSessionBar
// decides every word and whether Mute is offered (the session may have
// nothing to mute); this only draws them. **Hang up is outlined in dangerColor**,
// never a filled red block; both buttons are full touch targets, round,
// with a visible focus, Tab going Mute, the line, Hang up (the visual
// order). A tap on the line shows the session's own screen again when its
// mode has one. Announced politely as it appears.
Rectangle
{
  id: in_call_bar

  property var session: ({})

  signal muteToggled()
  signal hungUp()
  signal opened()

  readonly property real topInset: SafeArea.margins.top
  // Announced when a session appears, from the one map that carries both: the id and its sentence never disagree.
  readonly property string shownSessionId: session.sessionId || ""
  onShownSessionIdChanged:
  {
    if( shownSessionId.length > 0 && session.text )
      in_call_bar.Accessible.announce( session.text, Accessible.Polite )
  }

  Layout.fillWidth: true
  Layout.preferredHeight: bar_layout.implicitHeight + 16 + topInset
  color: Qt.alpha( theme.accentColor, 0.12 )
  Accessible.role: Accessible.Grouping
  Accessible.name: session.text || ""

  Rectangle
  {
    anchors.bottom: parent.bottom
    width: parent.width
    height: 1
    color: theme.infoBannerBorderColor
  }

  component BarButton: AbstractButton
  {
    id: bar_button
    property string iconName
    property color tint: theme.textPrimaryColor
    property bool danger: false
    implicitWidth: 44
    implicitHeight: 44
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    display: AbstractButton.IconOnly
    Accessible.role: Accessible.Button
    Accessible.name: text

    contentItem: Item
    {
      Icon
      {
        anchors.centerIn: parent
        name: bar_button.iconName
        size: 22
        color: bar_button.tint
      }
    }

    background: Rectangle
    {
      radius: width / 2
      color: bar_button.down ? Qt.alpha( bar_button.tint, 0.16 ) : bar_button.hovered ? Qt.alpha( bar_button.tint, 0.08 ) : "transparent"
      border.width: bar_button.visualFocus ? 2 : 1
      border.color: bar_button.visualFocus ? theme.accentColor : bar_button.tint
    }

    PlainToolTip
    {
      visible: bar_button.hovered && bar_button.text.length > 0
      delay: 500
      plainText: bar_button.text
    }
  }

  RowLayout
  {
    id: bar_layout
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.topMargin: 8 + in_call_bar.topInset
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    spacing: 12

    BarButton
    {
      id: mute_button
      objectName: "inCallMuteButton"
      visible: in_call_bar.session.canMute === true
      iconName: in_call_bar.session.muted ? "mic-off" : "mic"
      tint: in_call_bar.session.muted ? theme.dangerColor : theme.textPrimaryColor
      // The state in words too, never the struck microphone alone: the tooltip says what a press does,
      // a screen reader hears one name and the state ("Mute, toggle button, checked").
      text: in_call_bar.session.muted
        ? qsTr( "Unmute" )
        //: A button: the verb.
        : qsTr( "Mute" )
      //: A button: the verb.
      Accessible.name: qsTr( "Mute" )
      checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
      checked: in_call_bar.session.muted === true
      onToggled: toggle()
      onClicked: in_call_bar.muteToggled()
    }

    // Who, then where it stands and how long; a tap shows the session's own screen again when there is one.
    // A screen reader hears the sentence as the name and the length as the description: never a name
    // that changes every second.
    Item
    {
      id: line_item
      Layout.fillWidth: true
      implicitHeight: line_column.implicitHeight
      activeFocusOnTab: in_call_bar.session.canOpen === true
      Accessible.role: in_call_bar.session.canOpen === true ? Accessible.Button : Accessible.StaticText
      Accessible.name: in_call_bar.session.text || ""
      Accessible.description: in_call_bar.session.duration || ""
      Accessible.onPressAction: in_call_bar.opened()
      Keys.onReturnPressed: in_call_bar.opened()
      Keys.onEnterPressed: in_call_bar.opened()
      Keys.onSpacePressed: in_call_bar.opened()

      Column
      {
        id: line_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: 0

        // The name alone on its line: shortened when it must be.
        PlainLabel
        {
          width: parent.width
          horizontalAlignment: Text.AlignHCenter
          text: in_call_bar.session.otherName || ""
          elide: Text.ElideRight
          font.weight: Font.DemiBold
          color: theme.textPrimaryColor
          Accessible.ignored: true
        }

        Row
        {
          anchors.horizontalCenter: parent.horizontalCenter
          spacing: 0

          Icon
          {
            anchors.verticalCenter: parent.verticalCenter
            name: in_call_bar.session.iconName ? in_call_bar.session.iconName : "ball"
            size: 14
            color: theme.accentColor
          }

          Item { width: 5; height: 1 }

          PlainLabel
          {
            id: state_label
            text: in_call_bar.session.stateText || ""
            font.pointSize: theme.fontSizeCaption
            color: theme.accentColor
            Accessible.ignored: true
          }

          BreathingDots
          {
            font: state_label.font
            color: theme.accentColor
          }

          PlainLabel
          {
            visible: text.length > 0
            leftPadding: 6
            text: in_call_bar.session.duration || ""
            font.pointSize: theme.fontSizeCaption
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 } // the digits keep their width as they tick
            color: theme.accentColor
            Accessible.ignored: true
          }
        }
      }

      MouseArea
      {
        anchors.fill: parent
        enabled: in_call_bar.session.canOpen === true
        cursorShape: Qt.PointingHandCursor
        onClicked: in_call_bar.opened()
      }

      Rectangle
      {
        anchors.fill: parent
        anchors.margins: -4
        radius: 8
        color: "transparent"
        border.width: 2
        border.color: theme.accentColor
        visible: line_item.activeFocus
      }
    }

    BarButton
    {
      id: hang_up_button
      objectName: "inCallHangUpButton"
      iconName: "phone-off"
      tint: theme.dangerColor
      text: qsTr( "Hang up" )
      onClicked: in_call_bar.hungUp()
    }
  }
}
