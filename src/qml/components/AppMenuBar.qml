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

// The menu bar, loaded on macOS only (Main.qml): Controls' own MenuBar,
// turned by Qt into the native global menu bar there; Windows and Linux
// have no in-window bar, their keys in AppShortcuts.qml. Drawn with the
// theme where it is not native (its tests run on any desktop). Every entry
// is an AppMenuItem over one of appActions' commands, so the menu, the tray
// and the keys share one definition; the items carry their keys, which the
// macOS menus show.
//
// File: the resource and data folders, Back up... and Restore from a backup
// file... (a computer's only: a phone's BeeBEEP has no backup yet), Close Window (Cmd+W: the window's own
// close, BeeBEEP stays, as every Mac application), Settings..., Quit -- no Hide: the
// application menu's own "Hide BeeBEEP" (Cmd+H) is the one, as WhatsApp and
// Telegram on macOS, and AppShortcuts carries the person's own hide key. Edit:
// Find... (the list's search). Apps, the Apps tab's in a menu: its tools
// (File transfers, Preset messages, Import from BeeBEEP 5.x... only where an
// old installation can be imported), then every game and utility plugin, one
// entry each: what its Start does in the Apps tab (plugins), through appActions.requestApp() as every other
// entry through its action. "?": Tip of the day, About. On macOS Qt moves Settings, Quit and
// About into the application menu by their text, in every language through the words each
// translation gives Qt's "QCocoaMenuItem" (MacApplicationMenuWords); the help menu is titled
// "Help" there. Nothing is added disabled for a feature that does not exist
// yet.
MenuBar
{
  id: menu_bar

  // legacyImportController.available, fixed for the life of the process:
  // without it the entry and its separator are not there at all.
  required property bool showLegacyImport
  /** pluginController.plugins where the window has it (Main.qml); empty, the Apps menu lists its tools alone. */
  property var plugins: []
  // The Apps menu's plugin entries, as AppMenuItem reads an action: its name starts it, and the Apps tab asks how when there is more than one way.
  readonly property var pluginEntries:
  {
    const entries = []
    for( const plugin of menu_bar.plugins )
    {
      if( plugin.category !== "game" && plugin.category !== "utility" )
        continue // a call, a screen share: in a chat, never here
      if( ( plugin.soloModes || [] ).length + ( plugin.groupModes || [] ).length > 0 )
        entries.push( { key: plugin.id, text: plugin.name, iconName: "play", shortcut: undefined, shortcutText: "", enabled: appActions.shellReady,
                        trigger: function() { appActions.requestApp( plugin.id ) } } )
    }
    return entries
  }

  /** ChatWindows while a chat may have a window of its own: the Window menu is there for it. Null, there is none, as before. */
  property var chatWindows: null
  /** The main window, the menu's first. */
  property var mainWindow: null
  /** BeeBEEP's windows, the main one first, the one in front ticked: read again when one opens, closes or takes the focus. */
  property var windowEntries: []
  function readWindows()
  {
    const main_entry = menu_bar.mainWindow === null ? [] : [ { key: "main", text: menu_bar.mainWindow.title, iconName: "", shortcut: undefined, shortcutText: "",
      enabled: true, checked: menu_bar.mainWindow.active, trigger: function() { menu_bar.chatWindows.mainWindowRequested() } } ]
    menu_bar.windowEntries = menu_bar.chatWindows === null ? [] : main_entry.concat( menu_bar.chatWindows.menuEntries().map( entry => (
      { key: entry.chatId, text: entry.title, iconName: "", shortcut: undefined, shortcutText: "", enabled: true, checked: entry.active,
        trigger: function() { menu_bar.chatWindows.bringForward( entry.chatId ) } } ) ) )
  }
  Connections
  {
    target: menu_bar.chatWindows
    function onOpenChatsChanged() { Qt.callLater( menu_bar.readWindows ) }
    function onActiveChanged() { Qt.callLater( menu_bar.readWindows ) }
    function onTitlesChanged() { Qt.callLater( menu_bar.readWindows ) }
  }
  Connections
  {
    target: menu_bar.chatWindows !== null ? menu_bar.mainWindow : null
    function onActiveChanged() { Qt.callLater( menu_bar.readWindows ) }
    function onWindowTitleChanged() { Qt.callLater( menu_bar.readWindows ) }
  }
  onChatWindowsChanged: menu_bar.placeWindowMenu()
  function placeWindowMenu()
  {
    const shown = menu_bar.menuAt( menu_bar.count - 2 ) === window_menu
    if( menu_bar.chatWindows !== null && !shown )
      menu_bar.insertMenu( menu_bar.count - 1, window_menu ) // before Help, as on every Mac
    else if( menu_bar.chatWindows === null && shown )
      menu_bar.takeMenu( menu_bar.count - 2 )
    menu_bar.readWindows()
  }

  // **Its words said again once it is in**: Qt gives macOS an item added to a
  // menu already there without its text nor its tick, and tells them only at
  // their next change -- a blank row until then.
  function addLateItem( menu, item )
  {
    menu.addItem( item )
    item.action.textChanged( item.action.text )
  }

  readonly property bool isMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"

  // A menu as wide as its widest entry: the styles' fixed 200 px cut "Hide
  // BeeBEEP" short beside a longer own key (ShortcutSettings).
  function menuWidth( menu )
  {
    var widest = 0
    for( var i = 0; i < menu.count; ++i )
    {
      var item = menu.itemAt( i )
      if( item )
        widest = Math.max( widest, item.implicitWidth )
    }
    return Math.max( menu.implicitWidth, widest + menu.leftPadding + menu.rightPadding )
  }

  background: Rectangle
  {
    implicitHeight: 28
    color: theme.headerColor

    Rectangle
    {
      width: parent.width
      height: 1
      anchors.bottom: parent.bottom
      color: theme.dividerColor
    }
  }

  Menu
  {
    id: file_menu
    width: menu_bar.menuWidth( file_menu )
    objectName: "fileMenu"
    title: qsTr( "&File" )

    AppMenuItem { objectName: "openResourceFolderItem"; appAction: appActions.openResourceFolder }
    AppMenuItem { objectName: "openDataFolderItem"; appAction: appActions.openDataFolder }
    MenuSeparator {}
    AppMenuItem { objectName: "backUpItem"; appAction: appActions.backUp }
    AppMenuItem { objectName: "restoreBackupItem"; appAction: appActions.restoreBackup }
    MenuSeparator {}
    AppMenuItem { objectName: "closeWindowItem"; appAction: appActions.closeWindow }
    AppMenuItem { objectName: "settingsItem"; appAction: appActions.settings }
    AppMenuItem { objectName: "quitItem"; appAction: appActions.quit }
  }

  Menu
  {
    id: edit_menu
    width: menu_bar.menuWidth( edit_menu )
    objectName: "editMenu"
    title: qsTr( "&Edit" )

    AppMenuItem { objectName: "findItem"; appAction: appActions.find }
  }

  Menu
  {
    id: apps_menu
    width: menu_bar.menuWidth( apps_menu )
    objectName: "appsMenu"
    title: qsTr( "&Apps" )

    AppMenuItem { objectName: "fileTransfersItem"; appAction: appActions.fileTransfers }
    AppMenuItem { objectName: "presetMessagesItem"; appAction: appActions.presetMessages }
    AppMenuItem { id: import_legacy_item; objectName: "importLegacyItem"; appAction: appActions.importLegacy }
    MenuSeparator { id: plugins_separator; visible: menu_bar.pluginEntries.length > 0 }

    Instantiator
    {
      model: menu_bar.pluginEntries
      delegate: AppMenuItem
      {
        required property var modelData
        objectName: "appsMenuItem_" + modelData.key
        appAction: modelData
      }
      onObjectAdded: ( index, object ) => menu_bar.addLateItem( apps_menu, object )
      onObjectRemoved: ( index, object ) => apps_menu.removeItem( object )
    }
  }

  Menu
  {
    id: help_menu
    width: menu_bar.menuWidth( help_menu )
    objectName: "helpMenu"
    // "?" as in BeeBEEP 5 on Windows and Linux; macOS expects "Help".
    title: menu_bar.isMac ? qsTr( "Help" ) : qsTr( "?" )

    AppMenuItem { objectName: "tipOfTheDayItem"; appAction: appActions.tipOfTheDay }
    AppMenuItem { objectName: "aboutItem"; appAction: appActions.about }
  }

  // Placed by placeWindowMenu(), not a child menu: those are in the bar from the start.
  readonly property Menu windowMenu: Menu
  {
    id: window_menu
    width: menu_bar.menuWidth( window_menu )
    objectName: "windowMenu"
    title: qsTr( "&Window" )

    AppMenuItem
    {
      objectName: "minimizeWindowItem"
      //: The Mac menu bar's Window menu: the window in front goes to the Dock.
      appAction: ( { text: qsTr( "Minimize" ), shortcut: "Ctrl+M", shortcutText: "", enabled: true, trigger: function() { menu_bar.chatWindows.minimizeFront() } } )
    }
    AppMenuItem
    {
      objectName: "zoomWindowItem"
      //: The Mac menu bar's Window menu: the window in front as large as the screen, or back.
      appAction: ( { text: qsTr( "Zoom" ), shortcut: undefined, shortcutText: "", enabled: true, trigger: function() { menu_bar.chatWindows.zoomFront() } } )
    }
    MenuSeparator {}
    AppMenuItem
    {
      objectName: "raiseAllWindowsItem"
      //: The Mac menu bar's Window menu: every window of BeeBEEP over the other programs'.
      appAction: ( { text: qsTr( "Bring All to Front" ), shortcut: undefined, shortcutText: "", enabled: true, trigger: function() { menu_bar.chatWindows.raiseAll() } } )
    }
    MenuSeparator { visible: menu_bar.windowEntries.length > 0 }

    Instantiator
    {
      model: menu_bar.windowEntries
      delegate: AppMenuItem
      {
        required property var modelData
        objectName: "windowMenuItem_" + modelData.key
        appAction: modelData
      }
      onObjectAdded: ( index, object ) => menu_bar.addLateItem( window_menu, object )
      onObjectRemoved: ( index, object ) => window_menu.removeItem( object )
    }
  }

  // Removed, never hidden: a native macOS menu ignores an item's visible.
  Component.onCompleted:
  {
    menu_bar.placeWindowMenu()
    if( !menu_bar.showLegacyImport )
      apps_menu.removeItem( import_legacy_item )
  }
}
