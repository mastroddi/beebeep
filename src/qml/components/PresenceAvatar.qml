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

// A person's avatar as a list of people shows it: in colour while it can be
// written to, grey otherwise; the Bluetooth badge on the lower left while
// Bluetooth is its only link (outlined when it is only heard nearby); the
// presence status's mark on the lower right while it has one -- red with
// the people glyph while Busy, red with the phone while in a call, amber
// with the clock while away, grey for a status a newer BeeBEEP sent.
// Every fact is a property, set by the list (ContactDelegate.qml from its
// model's roles, MemberRow.qml from userAsMap()); size it from outside. A
// group's row (isGroup) draws the group's glyph, in colour while another
// member can be written to.
Item
{
  id: presence_avatar

  property int userId: 0
  property var avatarVersion: 0
  property string displayName
  property string colorHex
  property bool isGroup: false
  property bool initialsOnly: false
  property bool online: false
  /** Not linked, but written to through a relay: kept in colour. */
  property bool relayed: false
  /** Heard one Bluetooth hop away, neither online nor relayed: the badge outlined. */
  property bool nearby: false
  property bool overBluetooth: false
  /** ShownPresence's key: "" for Available, which shows nothing. */
  property string presence
  /** False where the status does not count (not a contact): no mark. */
  property bool showsMark: true
  property bool desaturated: !online && !relayed
  /** The surrounding text names the person: the avatar says nothing. */
  property bool accessibleSilent: false

  AvatarImage
  {
    anchors.fill: parent
    userId: presence_avatar.userId
    avatarVersion: presence_avatar.avatarVersion
    displayName: presence_avatar.displayName
    colorHex: presence_avatar.colorHex
    isGroup: presence_avatar.isGroup
    initialsOnly: presence_avatar.initialsOnly
    desaturated: presence_avatar.desaturated
    Accessible.ignored: presence_avatar.accessibleSilent
  }

  // Left, where the presence mark on the right leaves room (mirrored right to left).
  BluetoothBadge
  {
    visible: ( presence_avatar.online && presence_avatar.overBluetooth ) || presence_avatar.nearby
    outlined: !presence_avatar.online
    anchors.left: parent.left
    anchors.bottom: parent.bottom
    anchors.leftMargin: -2
    anchors.bottomMargin: -2
  }

  Rectangle
  {
    objectName: "contactMark"
    visible: presence_avatar.showsMark && presence_avatar.presence.length > 0
    width: 18
    height: 18
    radius: 9
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.rightMargin: -2
    anchors.bottomMargin: -2
    // The glyph reads at 4.5:1 or more on every fill, in both themes (PresenceText.markGlyphColor()).
    color: PresenceText.markColor( presence_avatar.presence, theme )
    border.width: 2
    border.color: theme.surfaceColor

    Icon
    {
      objectName: "contactMarkGlyph"
      anchors.centerIn: parent
      name: PresenceText.markIcon( presence_avatar.presence )
      size: 11
      color: PresenceText.markGlyphColor( presence_avatar.presence, theme )
      Accessible.ignored: true
    }
  }
}
