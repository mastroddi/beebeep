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
import "MenuInk.js" as MenuInk

// A menu entry that is one choice of several, drawn as a radio item: a ring,
// with a dot when it is the one chosen. Put the entries of one choice in one
// ButtonGroup; the group keeps exactly one ticked.
// **Deliberately its own indicator**: the styles draw a MenuItem's mark as a
// check box only. It takes the style's place (its width, the label after
// it), so a radio entry lines up with the check box entries of its menu.
// **In the label's own colour** (MenuInk.js), which is not every style's
// highlightedText on a highlighted entry.
MenuItem
{
  id: radio_menu_item

  checkable: true

  indicator: Item
  {
    objectName: "radioMenuIndicator"
    readonly property color markColor: MenuInk.of( radio_menu_item )
    implicitWidth: 14
    implicitHeight: 14
    x: radio_menu_item.mirrored ? radio_menu_item.width - width - radio_menu_item.rightPadding : radio_menu_item.leftPadding
    y: radio_menu_item.topPadding + ( radio_menu_item.availableHeight - height ) / 2

    Rectangle
    {
      anchors.fill: parent
      radius: width / 2
      color: "transparent"
      border.width: 1
      border.color: radio_menu_item.highlighted ? parent.markColor : theme.textSecondaryColor
    }

    Rectangle
    {
      anchors.centerIn: parent
      width: 6
      height: 6
      radius: 3
      color: parent.markColor
      visible: radio_menu_item.checked
    }
  }
}
