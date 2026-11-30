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
import "../components"

// What the plugin loader refused this run, one notice each -- shown once
// as a snackbar when the window comes up, and kept here for the run, behind
// the Apps tab's row (AppsScreen.qml): the reason names the file and why (not
// signed, made for another version). **A folder of the data folder's
// plugins/ has Uninstall** (an old Mini App's id, a broken manifest: it
// never registered, so it has no card of its own) -- asked and said as a Mini
// App's, its folder's name its only name; never a library beside the
// executable or in the application bundle. The page goes with its last notice.
SettingsPage
{
  id: load_notices_screen
  objectName: "pluginLoadNoticesScreen"
  title: qsTr( "Could not be loaded" )

  Repeater
  {
    model: pluginController.loadNoticeItems

    delegate: NoticeBar
    {
      required property var modelData
      Layout.fillWidth: true
      warning: true
      card: true
      title: qsTr( "A plugin could not be loaded" )
      text: modelData.text

      ActionButton
      {
        objectName: "pluginNoticeUninstallButton"
        visible: modelData.uninstallable === true
        kind: "danger"
        iconName: "trash"
        text: qsTr( "Uninstall" )
        onClicked:
        {
          uninstall_dialog.path = modelData.path
          uninstall_dialog.name = modelData.name
          uninstall_dialog.open()
        }
      }
    }
  }

  ConfirmDialog
  {
    id: uninstall_dialog
    objectName: "pluginNoticeUninstallDialog"
    property string path: ""
    property string name: ""
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( load_notices_screen.width * 0.9, 340 )
    //: The question before a folder that could not be loaded is removed, name first: %1 its folder's name ("bee2048").
    heading: qsTr( "%1 - Uninstall" ).arg( uninstall_dialog.name )
    actions: ConfirmAction
    {
      text: qsTr( "Uninstall" )
      accessibleName: qsTr( "Uninstall %1" ).arg( uninstall_dialog.name )
      destructive: true
      onTriggered: pluginController.uninstallFolder( uninstall_dialog.path )
    }

    PlainLabel
    {
      objectName: "pluginNoticeUninstallQuestion"
      width: parent.width
      wrapMode: Text.WordWrap
      //: %1 the folder's name ("bee2048").
      text: qsTr( "Uninstall %1 from this device?" ).arg( uninstall_dialog.name )
    }
  }

  // The last notice gone: nothing is left to read here.
  Connections
  {
    target: pluginController
    function onLoadNoticesChanged()
    {
      if( pluginController.loadNotices.length === 0 && load_notices_screen.StackView.view )
        load_notices_screen.StackView.view.back()
    }
  }
}
