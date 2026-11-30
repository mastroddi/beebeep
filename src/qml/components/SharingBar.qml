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

// The bar on top of every screen while this side shares its screen
// (Shell.qml, first of the top column, above the in-call bar): the monitor,
// "You are sharing your screen with Laura", then Stop sharing -- the same on
// every size, in the danger tint so it is never mistaken for a notice.
// ScreenSharingBar decides the words and whether it shows; this only draws
// them. **Stop sharing is an ActionButton of the danger kind**, never a red
// block; a full touch target with a visible focus. **The mode's options**
// (share.options, "Optimize for video" and Pause) are switches before Stop on a wide
// window and on a row of their own under it on a narrow one, so the
// sentence is never squeezed; Tab follows what the eye reads. Announced
// politely as it appears.
Rectangle
{
  id: sharing_bar

  property var share: ({})

  signal stopped()
  signal optionToggled( string optionId, bool on )

  readonly property real topInset: SafeArea.margins.top
  readonly property var options: share.options || []
  // Under this width the switches leave the first row: a phone-sized window keeps the sentence readable.
  readonly property bool narrow: width < 640
  readonly property string shownSessionId: share.sessionId || ""
  onShownSessionIdChanged:
  {
    if( shownSessionId.length > 0 && share.text )
      sharing_bar.Accessible.announce( share.text, Accessible.Polite )
  }

  Layout.fillWidth: true
  Layout.preferredHeight: bar_layout.implicitHeight + 16 + topInset
  color: Qt.alpha( theme.dangerColor, 0.12 )
  Accessible.role: Accessible.Grouping
  Accessible.name: share.text || ""

  Rectangle
  {
    anchors.bottom: parent.bottom
    width: parent.width
    height: 1
    color: Qt.alpha( theme.dangerColor, 0.4 )
  }

  Component
  {
    id: option_switch

    Switch
    {
      required property var modelData
      objectName: "sharingBarOption_" + modelData.id
      text: modelData.name
      checked: modelData.on === true
      PlainToolTip
      {
        visible: parent.hovered && parent.modelData.description.length > 0
        plainText: parent.modelData.description
        delay: 600
      }
      Accessible.name: modelData.name
      Accessible.description: modelData.description
      onToggled: sharing_bar.optionToggled( modelData.id, checked )
    }
  }

  ColumnLayout
  {
    id: bar_layout
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.topMargin: 8 + sharing_bar.topInset
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    spacing: 4

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 10

      Icon
      {
        name: "monitor"
        size: 20
        color: theme.dangerColor
        Accessible.ignored: true
      }

      PlainLabel
      {
        objectName: "sharingBarText"
        Layout.fillWidth: true
        text: sharing_bar.share.text || ""
        wrapMode: Text.WordWrap
        // A phone: "... with Laura (paused)" beside Stop takes three in English, four in a language 1.6 times longer;
        // the state at its end must never be the part elided.
        maximumLineCount: 5
        elide: Text.ElideRight
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.ignored: true
      }

      Repeater
      {
        model: sharing_bar.narrow ? [] : sharing_bar.options
        delegate: option_switch
      }

      ActionButton
      {
        objectName: "sharingBarStopButton"
        kind: "danger"
        iconName: "stop"
        text: qsTr( "Stop sharing" )
        onClicked: sharing_bar.stopped()
      }
    }

    // A narrow window: the switches on their own row, under the sentence.
    Flow
    {
      Layout.fillWidth: true
      Layout.leftMargin: 30 // under the sentence, past the monitor
      visible: sharing_bar.narrow && sharing_bar.options.length > 0
      spacing: 12

      Repeater
      {
        model: sharing_bar.narrow ? sharing_bar.options : []
        delegate: option_switch
      }
    }
  }
}
