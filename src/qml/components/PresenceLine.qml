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
import "PresenceText.js" as PresenceText

// The line under a person's name in a list of people: where they are now,
// one line of the four, never two. Online: "Online" in green, or the
// presence status's word in its colour ("Busy", "In a call"), "Online via
// Bluetooth" when Bluetooth is its only link, "Not responding" in
// secondary text while its links stopped answering (runtime only, nothing
// the peer declared). Not linked but reached through a relay: "Online
// through Massimo", in green -- writing to it works. Heard one Bluetooth
// hop away: a Bluetooth glyph and "Nearby over Bluetooth" in the accent,
// a hint, never "Online". Otherwise "Last seen" and when; nothing for
// someone never linked. Hidden when it has nothing to say, so a list's
// spacing counts no empty line. spokenText says it for a screen reader.
ColumnLayout
{
  id: presence_line

  property bool online: false
  property bool notResponding: false
  /** ShownPresence's key: "" for Available, and for whoever the status does not count. */
  property string presence
  property bool overBluetooth: false
  /** Who passes our messages on, when only a relay reaches the person; "" otherwise. */
  property string relayName
  property bool nearby: false
  /** A date, or undefined for never linked. */
  property var lastConnection

  //: A user's status when they are online and only Bluetooth connects you, no Wi-Fi or network.
  readonly property string onlineWord: overBluetooth ? qsTr( "Online via Bluetooth" ) : qsTr( "Online" )
  // The presence status's word ("Busy", "In a call"), empty while Available.
  readonly property string presenceWord: PresenceText.word( presence )
  //: A user's status when only another BeeBEEP passes our messages on: %1 is the name of whoever runs that BeeBEEP.
  readonly property string relayedLine: !online && relayName.length > 0 ? qsTr( "Online through %1" ).arg( relayName ) : ""
  //: A contact's status when their phone or computer is heard one Bluetooth hop away, with no connection: a hint that they are near, not that they are online.
  readonly property string nearbyLine: !online && relayedLine.length === 0 && nearby ? qsTr( "Nearby over Bluetooth" ) : ""
  /** What the line says, for a screen reader: the status online, else the relay's or the nearby line. */
  readonly property string spokenText: online ? ( presenceWord.length > 0 ? presenceWord : onlineWord ) : relayedLine.length > 0 ? relayedLine : nearbyLine
  /** When they were last connected, in words; "" when another line says where they are. */
  readonly property string lastSeenLine: showsLastSeen ? qsTr( "Last seen: %1" ).arg( DateTimeFormat.formatSmartTimestamp( lastConnection ) ) : ""
  readonly property bool showsLastSeen: !online && relayedLine.length === 0 && nearbyLine.length === 0 && !!lastConnection
  /** Everything known about where they are, in words: the status, then how when it is not direct, or when they were last seen. A row that shows none of it says this. */
  readonly property string fullText: [ online ? ( notResponding ? qsTr( "Not responding" ) : presenceWord ) : "",
                                       online && ( overBluetooth || ( presenceWord.length === 0 && !notResponding ) ) ? onlineWord : "",
                                       relayedLine, nearbyLine, lastSeenLine ].filter( part => part.length > 0 ).join( ", " )
  /** One of the four lines has something to say: hidden otherwise. */
  readonly property bool hasText: online || relayedLine.length > 0 || nearbyLine.length > 0 || showsLastSeen

  visible: hasText
  spacing: 0

  PlainLabel
  {
    objectName: "contactOnlineLabel"
    horizontalAlignment: Text.AlignLeft
    Layout.fillWidth: true
    visible: presence_line.online
    text: presence_line.notResponding
      ? qsTr( "Not responding" )
      : presence_line.presenceWord.length > 0
        ? presence_line.presenceWord
        : presence_line.onlineWord
    color: presence_line.notResponding ? theme.textSecondaryColor
         : presence_line.presence.length > 0 ? PresenceText.wordColor( presence_line.presence, theme )
         : theme.onlineTextColor
    font.pointSize: theme.fontSizeCaption
    wrapMode: Text.WordWrap
  }

  PlainLabel
  {
    objectName: "contactRelayedLabel"
    horizontalAlignment: Text.AlignLeft
    Layout.fillWidth: true
    visible: presence_line.relayedLine.length > 0
    text: presence_line.relayedLine
    color: theme.onlineTextColor
    font.pointSize: theme.fontSizeCaption
    wrapMode: Text.WordWrap
  }

  RowLayout
  {
    Layout.fillWidth: true
    visible: presence_line.nearbyLine.length > 0
    spacing: 4

    Icon
    {
      Layout.alignment: Qt.AlignTop
      name: "bluetooth"
      size: 14
      color: theme.accentColor
      Accessible.ignored: true
    }

    PlainLabel
    {
      objectName: "contactNearbyLabel"
      horizontalAlignment: Text.AlignLeft
      Layout.fillWidth: true
      text: presence_line.nearbyLine
      color: theme.accentColor
      font.pointSize: theme.fontSizeCaption
      font.weight: Font.Medium
      wrapMode: Text.WordWrap
    }
  }

  PlainLabel
  {
    objectName: "contactLastSeenLabel"
    horizontalAlignment: Text.AlignLeft
    Layout.fillWidth: true
    visible: presence_line.showsLastSeen
    text: presence_line.lastSeenLine
    color: theme.textSecondaryColor
    font.pointSize: theme.fontSizeCaption
    // A second line before eliding, at the system's largest text sizes.
    wrapMode: Text.WordWrap
    maximumLineCount: 2
    elide: Text.ElideRight
  }
}
