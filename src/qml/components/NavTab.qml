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
import QtQuick.Controls.Material

// One destination in Shell.qml's navigation: icon over a small label, an
// accent-soft pill behind the icon while selected, an optional unread
// badge on the icon's corner. The same component serves both the bottom
// TabBar (narrow window) and the side rail (wide window) so the two can
// never drift apart. A TabButton outside a TabBar is just a checkable
// button, which is exactly what the rail's Column needs.
//
// The icon and label are the control's own (icon.* + TextUnderIcon), not
// a custom contentItem: every style then renders and tints them the way
// it already knows how to, and only the background (the pill) is ours.
// Coloring the label goes through palette.buttonText, which
// Fusion/FluentWinUI3/macOS/iOS read -- Material reads its own attached
// properties instead, hence the one deliberately isolated Material
// import here: inert under any other style, never an error.
TabButton
{
  id: nav_tab

  /** False for an icon that is a real picture (the local user's avatar) and must not be recolored. */
  property bool tintIcon: true
  /** False on the wide-window side rail, which is icon-only (72px can't fit a translated label such as "Impostazioni"), and on a bottom bar where a label would not fit its cell (Shell.barShowsLabels). */
  property bool showLabel: true
  /** The count shown on the icon's corner; 0 hides the badge. */
  property int badgeCount: 0
  /** The badge's ground: what the number counts is told by the colour too, never by it alone (badgeCountPhrase). */
  property color badgeColor: theme.unreadBadgeColor
  /** The number's colour on badgeColor. */
  property color badgeTextColor: theme.textOnUnreadBadgeColor
  /** What the count means, in words ("3 unread"), joined to the tab's accessible name while the badge shows; the whole number, past the badge's 99+. */
  property string badgeCountPhrase: ""

  readonly property color currentColor: checked ? theme.tabActiveColor : theme.tabInactiveColor
  readonly property int pillWidth: theme.tabIconSize + 30
  readonly property int pillHeight: theme.tabIconSize + 8
  /** The tab's least height: the platform's tap minimum; the bottom bar's tabs ask for the theme's tabBarHeight. */
  property int minimumHeight: theme.touchTargetSize
  /** What the paddings below add to reach minimumHeight: the look stays, the hit area grows around it (the rail's icon-only tab is 40 tall without it). */
  readonly property real hitGrowth: Math.max( 0, minimumHeight - ( implicitContentHeight + 8 + ( showLabel ? 6 : 8 ) ) )

  /**
   * A press begins, the tab not chosen yet: by pointer or key, or by a
   * screen reader, whose press has no beginning of its own.
   */
  signal pressStarted()
  onPressed: nav_tab.pressStarted()
  // **Deliberately a button, never a tab, to a screen reader**: on Windows Qt
  // calls "selected" the tab with the focus, not the open one, so Narrator
  // finds nothing to press. The open one is told by the button's "on".
  Accessible.role: Accessible.Button
  Accessible.onPressAction:
  {
    nav_tab.pressStarted()
    nav_tab.click()
  }

  display: showLabel ? AbstractButton.TextUnderIcon : AbstractButton.IconOnly
  // Named by its word even when only the icon shows (the rail, a narrow bar).
  //: A navigation tab's accessible name: %1 is the tab's name, %2 what its badge counts.
  Accessible.name: nav_tab.badgeCount > 0 && nav_tab.badgeCountPhrase.length > 0 ? qsTr( "%1, %2" ).arg( nav_tab.text ).arg( nav_tab.badgeCountPhrase ) : nav_tab.text
  spacing: 4
  topPadding: 8 + Math.floor( hitGrowth / 2 )
  bottomPadding: ( showLabel ? 6 : 8 ) + Math.ceil( hitGrowth / 2 )
  leftPadding: 0
  rightPadding: 0
  // A point smaller than the caption size, regular weight: four tabs share
  // a 320px-wide phone, and a translated label ("Impostazioni") has to fit
  // its ~80px without eliding. Weight is carried by color, not boldness.
  font.pointSize: theme.fontSizeCaption - 1
  icon.width: theme.tabIconSize
  icon.height: theme.tabIconSize
  // "transparent" is icon.color's own documented "don't recolor" sentinel.
  icon.color: tintIcon ? currentColor : "transparent"
  palette.buttonText: currentColor
  Material.foreground: theme.tabInactiveColor
  Material.accent: theme.tabActiveColor

  background: Item
  {
    Rectangle
    {
      visible: nav_tab.checked
      width: nav_tab.pillWidth
      height: nav_tab.pillHeight
      radius: height / 2
      color: theme.accentSoftColor
      anchors.horizontalCenter: parent.horizontalCenter
      y: nav_tab.topPadding - ( nav_tab.pillHeight - theme.tabIconSize ) / 2
    }
  }

  // The keyboard's focus (a click never gives it), as on the lists' rows:
  // around the whole tab, since the pill alone says "selected".
  Rectangle
  {
    objectName: "focusRing"
    visible: nav_tab.visualFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: theme.chipRadius
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
    Accessible.ignored: true
  }

  // Overlaps the icon's own top-right corner rather than the whole
  // button's -- anchored to the button's edge it read as stuck to the nav
  // bar's boundary, anchored to the bottom it collided with the label.
  Rectangle
  {
    objectName: "navTabBadge"
    visible: nav_tab.badgeCount > 0
    z: 1 // above the button's own internal icon/label content, which otherwise paints over a same-z sibling
    width: Math.max( 16, badge_label.implicitWidth + 6 )
    height: 16
    radius: height / 2
    color: nav_tab.badgeColor
    anchors.top: parent.top
    anchors.topMargin: nav_tab.topPadding - 4
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.horizontalCenterOffset: theme.tabIconSize / 2 + 2

    PlainLabel
    {
      id: badge_label
      objectName: "navTabBadgeLabel"
      Accessible.ignored: true // the tab's own name says the number and what it counts
      anchors.centerIn: parent
      text: nav_tab.badgeCount > 99 ? "99+" : nav_tab.badgeCount
      color: nav_tab.badgeTextColor
      font.pixelSize: 10
      font.bold: true
    }
  }
}
