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

// The state of a private chat's person, on the corner of their avatar in
// the Chats list: a plain green disc online, the moon on amber away, the
// people on red busy, the phone on red in a call, the people on grey for a
// status a newer BeeBEEP sent; nothing offline. **Each its own shape**,
// never its colour alone. Silent for a screen reader: the row's own
// description says the word, and its tooltip.
// **Deliberately not the Users list's marks**: there a row already says
// "Online" in words, its avatar greyed while it cannot be written to, and a
// dot beside them would say it twice.
// Anchored by whoever draws it, in the corner of the avatar.
Rectangle
{
  id: chat_presence_mark

  property bool online: false
  /** ShownPresence's key: "" for Available. */
  property string presence

  /** A glyph needs the room; the plain disc reads smaller. */
  readonly property bool hasGlyph: presence.length > 0

  visible: online
  implicitWidth: hasGlyph ? 18 : 15
  implicitHeight: implicitWidth
  radius: width / 2
  color: hasGlyph ? PresenceText.markColor( presence, theme ) : theme.onlineStatusColor
  // The row's own ground around it, which parts it from the avatar's colours.
  border.width: 2
  border.color: theme.surfaceColor
  Accessible.ignored: true

  Icon
  {
    objectName: "chatRowMarkGlyph"
    visible: chat_presence_mark.hasGlyph
    anchors.centerIn: parent
    name: chat_presence_mark.presence === "away" ? "moon" : PresenceText.markIcon( chat_presence_mark.presence )
    size: 11
    color: PresenceText.markGlyphColor( chat_presence_mark.presence, theme )
    Accessible.ignored: true
  }
}
