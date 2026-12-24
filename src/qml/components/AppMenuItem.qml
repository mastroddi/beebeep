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

// One menu bar entry bound to one AppAction: icon, label, shortcut and
// enabled come from it, and choosing the entry calls its trigger() -- the
// entry itself decides nothing. The icon is the action's (iconName), small,
// in the text's own colour, or a picture of its own in its own colours (a
// Mini App's, iconSource), its place kept when an action has neither so the
// labels stay in one column. The shortcut is printed beside the label, which
// Fusion and Basic do not do on their own; on macOS the whole menu is
// native and this contentItem is never drawn.
//
// **The highlight is drawn here, with the text that goes on it, both from
// the theme's own tokens**: the entry under the pointer or the keyboard is
// the accent with the text meant for it, the others the primary text, on
// every style -- the values Main.qml gives the window's palette, read
// straight from the theme. Left to the style, FluentWinUI3 lit the entry
// with a light grey of its own while the text took the highlightedText
// meant for the accent (white on light grey, unreadable); and the menu,
// a popup with a window of its own there, drew the dark theme's entries
// in a dim grey the palette never reached.
MenuItem
{
  id: menu_item

  required property var appAction
  readonly property string iconSource: menu_item.appAction.iconSource ? menu_item.appAction.iconSource.toString() : ""

  action: Action
  {
    text: menu_item.appAction.text
    shortcut: menu_item.appAction.shortcut
    enabled: menu_item.appAction.enabled
    checkable: menu_item.appAction.checked !== undefined
    checked: menu_item.appAction.checked === true
    onTriggered:
    {
      menu_item.appAction.trigger()
      if( checkable )
        checked = Qt.binding( () => menu_item.appAction.checked === true ) // a press ticks nothing by itself
    }
  }

  background: Rectangle
  {
    objectName: "appMenuItemHighlight"
    radius: 4
    color: menu_item.highlighted ? theme.accentColor : "transparent"
  }

  contentItem: RowLayout
  {
    spacing: 24

    // The icon and the label, close together; the shortcut keeps its 24 px.
    RowLayout
    {
      Layout.fillWidth: true
      spacing: 10

      Icon
      {
        objectName: "appMenuItemIcon"
        Layout.preferredWidth: 16
        Layout.preferredHeight: 16
        size: 16
        name: menu_item.appAction.iconName || ""
        visible: name.length > 0 && menu_item.iconSource.length === 0
        color: menu_item_label.color
        Accessible.ignored: true
      }

      Image
      {
        objectName: "appMenuItemPicture"
        Layout.preferredWidth: 16
        Layout.preferredHeight: 16
        visible: menu_item.iconSource.length > 0
        source: menu_item.iconSource
        fillMode: Image.PreserveAspectFit
        smooth: true
        sourceSize: Qt.size( 16 * Screen.devicePixelRatio, 16 * Screen.devicePixelRatio )
        Accessible.ignored: true
      }

      Item
      {
        // The icon's place, for an action without one.
        visible: !( menu_item.appAction.iconName || "" ).length && menu_item.iconSource.length === 0
        Layout.preferredWidth: 16
        Layout.preferredHeight: 16
      }

      PlainLabel
      {
        id: menu_item_label
        Layout.fillWidth: true
        text: menu_item.text
        color: !menu_item.enabled ? theme.textDisabledColor : menu_item.highlighted ? theme.textOnAccentColor : theme.textPrimaryColor
        elide: Text.ElideRight
      }
    }

    PlainLabel
    {
      visible: text.length > 0
      text: menu_item.appAction.shortcutText
      color: !menu_item.enabled ? theme.textDisabledColor : menu_item.highlighted ? theme.textOnAccentColor : theme.textSecondaryColor
    }
  }
}
