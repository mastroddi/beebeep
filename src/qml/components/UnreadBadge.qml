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

// The unread-count pill: accent fill, contrasting bold number, hidden at
// zero. The same shape on a chat row, the Chats tab (NavTab draws its
// own smaller copy on the icon's corner) and the unread-jump chip.
Rectangle
{
  id: unread_badge

  property int count: 0

  visible: count > 0
  implicitWidth: Math.max( count_label.implicitWidth + 12, 20 )
  implicitHeight: 20
  radius: height / 2
  color: theme.unreadBadgeColor

  PlainLabel
  {
    id: count_label
    anchors.centerIn: parent
    text: unread_badge.count > 99 ? "99+" : unread_badge.count
    color: theme.textOnUnreadBadgeColor
    font.pixelSize: 12
    font.bold: true
  }
}
