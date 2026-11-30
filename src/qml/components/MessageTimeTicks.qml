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
import QtQuick.Layouts
import "DateTimeFormat.js" as DateTimeFormat

// A message's time and, on one's own, where it stands: one tick sent, two
// delivered, two in the accent read, a "!" not delivered -- the trailing end
// of a bubble's footer, and the same over a photo of the album screen.
// **Deliberately white over a photo, the read tick too**: the accent on the
// photo's dark scrim measures under 3:1 over a bright picture in both
// themes, so there the two ticks alone say delivered, and the message's
// info says read.
RowLayout
{
  id: time_ticks

  /** When the message was sent (the caller picks: an album's, a missed attempt's). */
  property var timestamp
  property bool isOwn: false
  /** ChatMessage::ReceiptState: 1 sent, 2 delivered, 3 read, 4 failed. */
  property int deliveryState: 0
  /** Drawn over a photo's scrim: white, whatever the theme. */
  property bool onImage: false
  /** The "!" is a button that asks notDeliveredRequested(); a mark alone otherwise. */
  property bool notDeliveredActionable: true

  readonly property bool delivered: deliveryState >= 2
  readonly property bool read: deliveryState === 3
  readonly property bool failed: deliveryState === 4
  /** The time and the plain ticks on a bubble: the bubble passes the shade readable on its own ground. */
  property color wordsColor: theme.textSecondaryColor
  /** The "!" of a message not delivered. */
  property color dangerWordsColor: theme.dangerColor
  readonly property color plainColor: onImage ? "#FFFFFF" : wordsColor

  signal notDeliveredRequested()

  spacing: 4

  // The tick grows with the time at a large text size, as its words do;
  // its desktop size is the floor, so a computer's footer stays as it was.
  FontMetrics
  {
    id: time_metrics
    font.pointSize: theme.fontSizeSmall
  }

  PlainText
  {
    objectName: "messageTimeText"
    text: DateTimeFormat.timeOfDay( time_ticks.timestamp )
    font.pointSize: theme.fontSizeSmall
    color: time_ticks.plainColor
  }

  Icon
  {
    objectName: "messageDeliveryIcon"
    visible: time_ticks.isOwn && !time_ticks.failed && time_ticks.deliveryState >= 1
    name: time_ticks.delivered ? "check-double" : "check"
    size: Math.max( 16, Math.round( time_metrics.height * 0.95 ) )
    color: time_ticks.read && !time_ticks.onImage ? theme.accentColor : time_ticks.plainColor
  }

  // Not delivered: a button where what to do about it is one tap away.
  Text
  {
    id: not_delivered_mark
    objectName: "notDeliveredMark"
    textFormat: Text.PlainText
    visible: time_ticks.isOwn && time_ticks.failed
    text: "!"
    font.pointSize: theme.fontSizeSmall
    font.bold: true
    color: time_ticks.onImage ? "#FFFFFF" : time_ticks.dangerWordsColor
    activeFocusOnTab: visible && time_ticks.notDeliveredActionable
    Accessible.role: time_ticks.notDeliveredActionable ? Accessible.Button : Accessible.StaticText
    Accessible.name: qsTr( "Not delivered" )
    Accessible.onPressAction: if( time_ticks.notDeliveredActionable ) time_ticks.notDeliveredRequested()
    Keys.onSpacePressed: time_ticks.notDeliveredRequested()
    Keys.onReturnPressed: time_ticks.notDeliveredRequested()
    Keys.onEnterPressed: time_ticks.notDeliveredRequested()

    Rectangle
    {
      anchors.fill: parent
      anchors.margins: -3
      visible: not_delivered_mark.activeFocus
      color: "transparent"
      radius: 3
      border.width: 2
      border.color: theme.accentColor
    }

    // A finger's target around one small character.
    MouseArea
    {
      anchors.fill: parent
      anchors.margins: -14
      enabled: time_ticks.notDeliveredActionable
      onClicked: time_ticks.notDeliveredRequested()
    }
  }
}
