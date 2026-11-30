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

// The Bluetooth mark on an avatar's lower corner: the person is online and
// Bluetooth carries what goes to them, no network link (UserListModel's
// isOverBluetooth). A disc in the accent, as the filled contact mark, with
// the Bluetooth glyph. **Outlined** for a person only heard nearby over
// Bluetooth (isNearby), not online: the surface's disc, an accent ring and
// an accent glyph -- filled or outlined tells the two apart without the
// colour. **Silent for a screen reader**: the line under the name already
// says "Online via Bluetooth" or "Nearby over Bluetooth". The caller anchors it -- the user list on the lower left,
// beside the contact mark on the right; the chat header on the lower right.
Rectangle
{
  id: bluetooth_badge

  /** The disc's side; the glyph takes six tenths of it. */
  property int side: 18
  /** True for a person heard nearby, not online: outlined instead of filled. */
  property bool outlined: false

  objectName: "bluetoothBadge"
  width: side
  height: side
  radius: side / 2
  color: outlined ? theme.surfaceColor : theme.accentColor
  border.width: outlined ? 1.5 : 2
  border.color: outlined ? theme.accentColor : theme.surfaceColor
  Accessible.ignored: true

  Icon
  {
    anchors.centerIn: parent
    name: "bluetooth"
    size: Math.round( bluetooth_badge.side * 0.6 )
    color: bluetooth_badge.outlined ? theme.accentColor : theme.textOnAccentColor
    Accessible.ignored: true
  }
}
