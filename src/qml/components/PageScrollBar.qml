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

// A scrolling page's vertical scroll bar: on a desktop shown all the while
// its content overflows, not only while it moves -- a mouse user has no
// other sign there is more below, the page's way on pinned under it. A
// phone scrolls by touch and shows its own while flicking.
ScrollBar
{
  id: control

  /** The Flickable it scrolls: its content past its height is what "overflows" means. */
  required property Flickable flickable

  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  policy: !isMobile && flickable.contentHeight > flickable.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded

  // **Deliberately the theme's handle, not the style's**: Fusion (macOS,
  // Linux) draws it in the palette's mid at three quarters opacity, about
  // 1.03:1 on the light page and 1.2:1 on the dark one -- "there is more
  // below" seen by nobody. The secondary text colour is at least 4.5:1 on
  // the page and on a card in both themes; hovered it darkens to the
  // primary text, held it takes the accent, so a grab shows. Shown while
  // AlwaysOn, or while it moves, then fades as the styles do.
  contentItem: Rectangle
  {
    implicitWidth: control.interactive ? ( control.hovered || control.pressed ? 8 : 6 ) : 3
    implicitHeight: implicitWidth
    radius: width / 2
    color: control.pressed ? theme.accentColor : control.hovered ? theme.textPrimaryColor : theme.textSecondaryColor
    opacity: control.policy === ScrollBar.AlwaysOn || ( control.active && control.size < 1.0 ) ? 1.0 : 0.0

    Behavior on opacity { NumberAnimation { duration: theme.reducedMotion ? 0 : 200 } }
  }
}
