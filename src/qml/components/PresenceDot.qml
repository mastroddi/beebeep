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
import "PresenceText.js" as PresenceText

// A person's presence as one small sign, where a row has no room for an
// avatar (the compact Users list). **Each status its own shape**, never its
// colour alone: online a full disc, offline an empty ring, and busy, in a
// call and away the marks an avatar carries on its corner, the same glyph on
// the same fill. A group's row has the group's glyph in the same place, so
// that the names stay aligned. Silent for a screen reader: the row's own
// description says the status in words.
Item
{
  id: presence_dot

  /** The sign's side: it grows with the row's text. */
  property int side: 16
  property bool isGroup: false
  property bool online: false
  /** Not linked, but written to through a relay: as online. */
  property bool relayed: false
  /** ShownPresence's key: "" for Available, and for whoever the status does not count. */
  property string presence

  /** Blocked: the X, whatever the presence. */
  property bool blocked: false
  /** A contact to verify: "?" on the status's own disc, or inside the ring while offline. */
  property bool toVerify: false

  readonly property bool reachable: online || relayed
  readonly property bool marked: !isGroup && !blocked && online && presence.length > 0

  implicitWidth: side
  implicitHeight: side
  Accessible.ignored: true

  // Online or not.
  Rectangle
  {
    objectName: "presenceDisc"
    visible: !presence_dot.isGroup && !presence_dot.blocked && !presence_dot.marked
    anchors.centerIn: parent
    width: presence_dot.toVerify ? presence_dot.side : Math.round( presence_dot.side * 0.75 )
    height: width
    radius: width / 2
    color: presence_dot.reachable ? theme.onlineTextColor : "transparent"
    border.width: presence_dot.reachable ? 0 : presence_dot.toVerify ? 1.5 : 2
    border.color: theme.textSecondaryColor
  }

  // Busy, in a call, away, or a status a newer BeeBEEP sent.
  Rectangle
  {
    objectName: "presenceMark"
    visible: presence_dot.marked
    anchors.fill: parent
    radius: width / 2
    color: PresenceText.markColor( presence_dot.presence, theme )
    // Away's amber alone is under 3:1 on the light theme's rows: an edge in the amber its word has.
    border.width: presence_dot.presence === "away" ? 1 : 0
    border.color: theme.warningTextColor

    Icon
    {
      visible: !presence_dot.toVerify
      anchors.centerIn: parent
      name: PresenceText.markIcon( presence_dot.presence )
      size: Math.round( presence_dot.side * 0.75 )
      color: PresenceText.markGlyphColor( presence_dot.presence, theme )
      Accessible.ignored: true
    }
  }

  PlainLabel
  {
    objectName: "toVerifySign"
    visible: presence_dot.toVerify && !presence_dot.isGroup && !presence_dot.blocked
    anchors.centerIn: parent
    text: "?" // a sign, not a word: the same in every language
    font.pixelSize: Math.round( presence_dot.side * 0.8 )
    font.weight: Font.Bold
    color: presence_dot.marked ? PresenceText.markGlyphColor( presence_dot.presence, theme ) : presence_dot.reachable ? theme.textOnAccentColor : theme.textSecondaryColor
    Accessible.ignored: true
  }

  Icon
  {
    objectName: "blockedSign"
    visible: presence_dot.blocked && !presence_dot.isGroup
    anchors.centerIn: parent
    name: "close"
    size: presence_dot.side + 4
    color: theme.dangerColor
    Accessible.ignored: true
  }

  Icon
  {
    objectName: "groupGlyph"
    visible: presence_dot.isGroup
    anchors.centerIn: parent
    name: "users"
    size: presence_dot.side + 2
    color: presence_dot.reachable ? theme.accentColor : theme.textSecondaryColor
    Accessible.ignored: true
  }
}
