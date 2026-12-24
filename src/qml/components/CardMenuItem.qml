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

// One entry of a menu drawn on a card (ContextMenu's, the chat header's
// "Chat options"): its icon, its label and, for a sub-menu, a chevron, all
// in the theme's colours, under the pointer or the keyboard the accent's
// soft tint.
//
// **Deliberately the whole look here, none of the style's**: the iOS style
// paints an entry on a grey of its own with a separator under it, and
// leaves room on the left for a check mark these entries never have;
// Material and FluentWinUI3 have their own too. Inside our card they read
// as a second, foreign menu, and the room on the left cut the label on the
// right.
MenuItem
{
  id: menu_item

  /** The icon's name under qrc:/icons/; empty keeps its place, so the labels stay in one column. */
  property string iconName
  /** A picture with colours of its own (a Mini App's icon), in the icon's place once it is there; empty for none. */
  property string iconUrl
  /** An entry that deletes: the icon and the label in the danger colour. */
  property bool destructive: false
  /** An entry that leads on to more entries without a sub-menu of its own (a message's "More"): a sub-menu's chevron. */
  property bool leadsOn: false
  /** An entry that cannot act now but still answers a press (it says why): greyed, never disabled, so it keeps focus and its label is the reason. */
  property bool muted: false
  /**
   * A way to talk that cannot start now (muted too, its label the reason): the icon drawn as a disabled one's.
   *
   * **Deliberately the icon only**: the label is the reason and stays readable in the muted colour; the
   * disabled colour on a glyph reads as "not now" at a glance, as the header's blocked call button.
   */
  property bool unavailable: false
  /** Why a muted entry cannot act now: under its label, and said by a screen reader. */
  property string note
  /** The first entry of a new group: a line over it, inside its own room, so the menu counts no row that is not an entry. */
  property bool startsGroup: false

  // Muted before destructive: an entry that cannot act now is never drawn in the colour of an act.
  readonly property color tint: !menu_item.enabled ? theme.textDisabledColor : menu_item.muted ? theme.textSecondaryColor
                                : menu_item.destructive ? theme.dangerColor : theme.textPrimaryColor

  implicitWidth: implicitContentWidth + leftPadding + rightPadding
  implicitHeight: Math.max( 40 + topInset, implicitContentHeight + topPadding + bottomPadding )
  topInset: startsGroup ? 9 : 0
  leftPadding: 12
  rightPadding: 16
  topPadding: 8 + topInset
  bottomPadding: 8
  Accessible.name: text
  Accessible.description: note

  Rectangle
  {
    objectName: "cardMenuItemGroupLine"
    visible: menu_item.startsGroup
    x: 8
    y: 4
    width: parent.width - 16
    height: 1
    color: theme.dividerColor
  }

  // A sub-menu's chevron is the row's own: the style's arrow and check indicator, out.
  arrow: null
  indicator: null

  contentItem: RowLayout
  {
    spacing: 12

    Item
    {
      Layout.preferredWidth: 20
      Layout.preferredHeight: 20

      Icon
      {
        objectName: "cardMenuItemIcon"
        anchors.fill: parent
        size: 20
        name: menu_item.iconName
        visible: name.length > 0 && !own_picture.visible
        color: menu_item.unavailable && menu_item.enabled ? theme.textDisabledColor : menu_item.tint
        Accessible.ignored: true
      }

      Image
      {
        id: own_picture
        objectName: "cardMenuItemPicture"
        anchors.fill: parent
        visible: status === Image.Ready
        source: menu_item.iconUrl
        sourceSize: Qt.size( 20 * Screen.devicePixelRatio, 20 * Screen.devicePixelRatio )
        Accessible.ignored: true
      }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 2

      PlainLabel
      {
        objectName: "cardMenuItemLabel"
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        text: menu_item.text
        color: menu_item.tint
        font.pointSize: theme.fontSizeBody
        // Wider than the window allows (a large text size): more lines, as WhatsApp's menus take.
        wrapMode: Text.Wrap
      }

      PlainLabel
      {
        objectName: "cardMenuItemNote"
        Layout.fillWidth: true
        visible: menu_item.note.length > 0
        horizontalAlignment: Text.AlignLeft
        text: menu_item.note
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        wrapMode: Text.Wrap
      }
    }

    Icon
    {
      Layout.preferredWidth: 16
      Layout.preferredHeight: 16
      size: 16
      name: "chevron-right"
      mirrorInRtl: true
      visible: menu_item.subMenu !== null || menu_item.leadsOn
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }
  }

  background: Rectangle
  {
    objectName: "cardMenuItemBackground"
    radius: theme.chipRadius - 2
    color: menu_item.highlighted || menu_item.down ? theme.accentSoftColor : "transparent"
  }
}
