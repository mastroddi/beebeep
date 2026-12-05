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
// old installation can be imported), then every game and utility plugin --
// its name to play alone where it has a mode for one, "<name> with..." for
// its Play with... (plugins), through appActions.requestApp() as every other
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
  // The Apps menu's plugin entries, as AppMenuItem reads an action: a game's name plays it alone, "<name> with..." invites.
  readonly property var pluginEntries:
  {
    const entries = []
    for( const plugin of menu_bar.plugins )
    {
      if( plugin.category !== "game" && plugin.category !== "utility" )
        continue // a call, a screen share: in a chat, never here
      if( ( plugin.soloModes || [] ).length > 0 )
        entries.push( { key: plugin.id, text: plugin.name, iconName: "play", shortcut: undefined, shortcutText: "", enabled: appActions.shellReady,
                        trigger: function() { appActions.requestApp( plugin.id, false ) } } )
      if( ( plugin.groupModes || [] ).length > 0 )
        //: The menu bar's Apps menu: invite people to a game; %1 is the game ("BeeChess").
        entries.push( { key: plugin.id + "/with", text: qsTr( "%1 with…" ).arg( plugin.name ), iconName: "users", shortcut: undefined, shortcutText: "",
                        enabled: appActions.shellReady, trigger: function() { appActions.requestApp( plugin.id, true ) } } )
    }
    return entries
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
      onObjectAdded: ( index, object ) => apps_menu.addItem( object )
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

  // Removed, never hidden: a native macOS menu ignores an item's visible.
  Component.onCompleted:
  {
    if( !menu_bar.showLegacyImport )
      apps_menu.removeItem( import_legacy_item )
  }
}
