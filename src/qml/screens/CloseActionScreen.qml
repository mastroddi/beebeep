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

// What the window's close button does -- pushed from
// SettingsGeneralScreen.qml (SystemTray/CloseAction, CloseActionSetting).
// The platform's default is marked: Minimize on Windows, where the taskbar
// button keeps the unread count; Hide in the tray elsewhere. The tray's icon
// and menu stay whichever is chosen. Never on a Mac. Applies instantly on tap.
Item
{
  id: close_action_screen

  readonly property string action: closeActionSetting.action
  // Asked once, as the page is made: an extension may add a tray while BeeBEEP runs, and the page is made at each opening.
  readonly property bool trayAvailable: windowHider.isTrayAvailable()

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "When the window is closed" )
      onBackRequested: close_action_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, close_action_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            objectName: "closeActionMinimize"
            title: qsTr( "Minimize it" )
            description: qsTr( "BeeBEEP stays on the taskbar, its button showing the unread messages." )
            isDefault: closeActionSetting.defaultAction === "Minimize"
            checked: close_action_screen.action === "Minimize"
            onClicked: closeActionSetting.action = "Minimize"
          }

          ChoiceRow
          {
            objectName: "closeActionHideInTray"
            title: qsTr( "Hide it in the tray" )
            description: close_action_screen.trayAvailable
                         ? qsTr( "BeeBEEP keeps running, its icon in the system tray." )
                         : qsTr( "This desktop has no system tray: the window is minimized instead." )
            isDefault: closeActionSetting.defaultAction === "HideInTray"
            checked: close_action_screen.action === "HideInTray"
            onClicked: closeActionSetting.action = "HideInTray"
          }

          ChoiceRow
          {
            objectName: "closeActionQuit"
            title: qsTr( "Quit BeeBEEP" )
            description: qsTr( "No messages arrive until you start it again." )
            checked: close_action_screen.action === "Quit"
            onClicked: closeActionSetting.action = "Quit"
          }
        }
      }
    }
  }
}
