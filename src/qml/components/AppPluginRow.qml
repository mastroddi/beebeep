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

// One game or utility plugin in the Apps tab (AppsScreen.qml), as a row of
// a SettingsSection card: a Mini App's own icon, masked as everywhere
// (image://miniapp, MiniAppIconProvider), or its category's when it brings
// none; its name, then under it how it is used (MiniAppWays: alone, with
// others) and **one Start**, which asks when there is more than one way
// (MiniAppStarter, the caller's). **A Mini App's row opens its
// info card** (opensInfo: its tap, its accessible action, Info in its menu
// -- a right click, a long press); only Start starts. A tool's row, which has
// no card, does what its button does.
//
// **Every row the same shape**: the name, the icons and the button
// under it starting where it starts, a phone's chevron at the right edge --
// no line of modes, which the card lists with their players and pace.
// The button is named with the Mini App ("Start 2048"). A row that opens a card is a button named by the app, first in
// the Tab order before its own button; a tool's row takes no focus, its
// button does.
Item
{
  id: app_plugin_row

  /** A plugin map of pluginController.plugins: id, name, listName, modes, soloModes, groupModes. */
  property var plugin: ( {} )
  /** The name in BeeBEEP's own lists ("Chess", not "Chess for BeeBEEP"): the row's and its button's. */
  readonly property string listName: app_plugin_row.plugin.listName || app_plugin_row.plugin.name || ""
  /** The line over the button: the plugin's name, or what just happened to it ("Bee2048 is installed."). */
  property string title: app_plugin_row.listName
  property string iconName: "ball"
  /** True: the line says that something went well, with a check before it in place of the icon. */
  property bool checked: false
  /** The Mini App's own icon (the plugin map's iconUrl), shown in the category icon's place; empty: iconName's. */
  property string iconSource: app_plugin_row.plugin.iconUrl || ""
  // What SettingsSection sets on its rows: the divider under every row but the last, the rounded first row.
  property bool showDivider: true
  property bool firstInCard: false
  property bool dividerHooked: false
  /** True: the row opens the Mini App's info card (infoRequested); false: its tap does what its button does. */
  property bool opensInfo: false
  /** The row whose card is open beside the list: lit. */
  property bool selected: false
  /** The chevron of a row that opens a card (a person must see that the row opens something); off where the lit row says it, beside the list. */
  property bool showsChevron: opensInfo

  // A Mini App turned off plays nothing: its row only opens its card, to turn it on again.
  readonly property bool canStart: app_plugin_row.plugin.turnedOff !== true
                                   && ( app_plugin_row.plugin.soloModes || [] ).length + ( app_plugin_row.plugin.groupModes || [] ).length > 0

  /** Start pressed: anchor is the button, for a menu of the ways to use it. */
  signal startRequested( Item anchor )
  /** The info card asked for: the tap, the accessible action or the menu's Info. */
  signal infoRequested()
  /** The row's menu asked for, at x, y in the row: a right click or a long press. */
  signal menuRequested( real x, real y )

  function activate()
  {
    if( app_plugin_row.opensInfo )
      app_plugin_row.infoRequested()
    else if( app_plugin_row.canStart )
      app_plugin_row.startRequested( start_button )
  }

  objectName: "appPluginRow_" + ( app_plugin_row.plugin.id || "" )
  implicitHeight: Math.max( theme.touchTargetSize + 8, content_grid.implicitHeight + 20 )

  activeFocusOnTab: app_plugin_row.opensInfo
  Keys.onReturnPressed: app_plugin_row.activate()
  Keys.onEnterPressed: app_plugin_row.activate()
  Keys.onSpacePressed: app_plugin_row.activate()

  Accessible.role: app_plugin_row.opensInfo ? Accessible.Button : Accessible.StaticText
  Accessible.name: app_plugin_row.title
  Accessible.focusable: app_plugin_row.opensInfo
  Accessible.onPressAction: if( app_plugin_row.opensInfo ) app_plugin_row.infoRequested()

  Rectangle
  {
    anchors.fill: parent
    color: row_area.pressed || app_plugin_row.selected ? theme.accentSoftColor : "transparent"
    topLeftRadius: app_plugin_row.firstInCard ? theme.cardRadius : 0
    topRightRadius: topLeftRadius
    bottomLeftRadius: app_plugin_row.showDivider ? 0 : theme.cardRadius
    bottomRightRadius: bottomLeftRadius
  }

  MouseArea
  {
    id: row_area
    anchors.fill: parent
    enabled: app_plugin_row.opensInfo || app_plugin_row.canStart
    onClicked: app_plugin_row.activate()
    onPressAndHold: function( mouse ) { if( app_plugin_row.opensInfo ) app_plugin_row.menuRequested( mouse.x, mouse.y ) }
  }

  TapHandler
  {
    enabled: app_plugin_row.opensInfo
    acceptedButtons: Qt.RightButton
    // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
    // event, so a finger's tap would open it too (a touch has the long press).
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
    onTapped: function( event_point ) { app_plugin_row.menuRequested( event_point.position.x, event_point.position.y ) }
  }

  GridLayout
  {
    id: content_grid
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    columnSpacing: 12
    rowSpacing: 8

    Item
    {
      visible: !app_plugin_row.checked
      Layout.row: 0
      Layout.column: 0
      Layout.preferredWidth: 32
      Layout.preferredHeight: 32
      Layout.alignment: Qt.AlignVCenter

      // The picture decorates: the row's name says which app it is.
      Image
      {
        objectName: "appPluginRowIcon"
        anchors.fill: parent
        visible: app_plugin_row.iconSource.length > 0
        source: app_plugin_row.iconSource
        fillMode: Image.PreserveAspectFit
        smooth: true
        sourceSize: Qt.size( 32 * Screen.devicePixelRatio, 32 * Screen.devicePixelRatio )
        Accessible.ignored: true
      }

      Rectangle
      {
        objectName: "appPluginRowCategoryIcon"
        anchors.fill: parent
        visible: app_plugin_row.iconSource.length === 0
        radius: theme.iconTileRadius
        color: theme.accentSoftColor

        Icon
        {
          anchors.centerIn: parent
          name: app_plugin_row.iconName
          size: 18
          color: theme.accentColor
          Accessible.ignored: true
        }
      }
    }

    ColumnLayout
    {
      Layout.row: 0
      Layout.column: 1
      Layout.fillWidth: true
      spacing: 2

      CheckedLine
      {
        objectName: "appPluginRowName"
        Layout.fillWidth: true
        text: app_plugin_row.title
        checked: app_plugin_row.checked
        color: theme.textPrimaryColor
      }

    }

    RowLayout
    {
      Layout.row: 1
      Layout.column: 1
      Layout.fillWidth: true
      visible: app_plugin_row.canStart
      spacing: 12

      MiniAppWays
      {
        objectName: "appPluginRowWays"
        inColumns: true
        plugin: app_plugin_row.plugin
      }

      ActionButton
      {
        id: start_button
        objectName: "appStartButton"
        iconName: "play"
        //: A button: the verb.
        text: qsTr( "Start" )
        //: The Apps tab's button that starts a Mini App; %1 is its name ("2048").
        Accessible.name: qsTr( "Start %1" ).arg( app_plugin_row.listName )
        onClicked: app_plugin_row.startRequested( start_button )
      }

      Item { Layout.fillWidth: true }
    }

    // It opens a page: at the row's right edge, across the name and the buttons.
    Icon
    {
      objectName: "appPluginRowChevron"
      Layout.row: 0
      Layout.column: 2
      Layout.rowSpan: 2
      Layout.alignment: Qt.AlignVCenter
      visible: app_plugin_row.showsChevron
      name: "chevron-right"
      mirrorInRtl: true
      size: 18
      color: theme.textDisabledColor
      Accessible.ignored: true // the row's role, a button, says it already
    }
  }



  // The keyboard's focus (a tap never gives it): a ring inside the row in
  // the accent colour, as a settings row's.
  Rectangle
  {
    objectName: "focusRing"
    visible: app_plugin_row.activeFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }

  Rectangle
  {
    visible: app_plugin_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14 + 32 + 12
    color: theme.dividerColor
  }
}
