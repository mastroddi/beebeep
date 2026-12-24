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

// How the window comes up at every start -- pushed from
// SettingsGeneralScreen.qml (Window/Start, StartWindowSetting), independent
// of the close button. Open by default; a new build's first start and a
// question only the person can answer open it whatever is chosen
// (SmartStartWindow). The words of the close button's page are its own,
// read from its context. Applies at the next start, on tap.
Item
{
  id: start_window_screen

  readonly property string start: startWindowSetting.start
  // Asked once, as the page is made: an extension may add a tray while BeeBEEP runs, and the page is made at each opening.
  readonly property bool trayAvailable: windowHider.isTrayAvailable()
  // Windows 11 keeps a new tray icon under the "^" arrow: said under the choice, on Windows only.
  readonly property bool windowsTray: Qt.platform.os === "windows"
  /** Set by a test only: a Mac's own words. */
  property bool onMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "At start" )
      onBackRequested: start_window_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, start_window_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            objectName: "startWindowNormal"
            title: qsTr( "Open the window" )
            isDefault: true
            enabled: !startWindowSetting.locked
            checked: start_window_screen.start === "normal"
            onClicked: startWindowSetting.start = "normal"
          }

          ChoiceRow
          {
            objectName: "startWindowMinimized"
            title: qsTranslate( "CloseActionScreen", "Minimize it" )
            enabled: !startWindowSetting.locked
            checked: start_window_screen.start === "minimized"
            onClicked: startWindowSetting.start = "minimized"
          }

          ChoiceRow
          {
            objectName: "startWindowTray"
            // A Mac's window is closed and BeeBEEP stays in the Dock, whatever its menu bar shows.
            title: start_window_screen.onMac ? qsTr( "Keep it closed" ) : qsTranslate( "CloseActionScreen", "Hide it in the tray" )
            description: start_window_screen.onMac ? qsTranslate( "StartAtLoginRow", "BeeBEEP stays in the Dock and receives your messages." )
                         : !start_window_screen.trayAvailable
                         ? qsTranslate( "CloseActionScreen", "This desktop has no system tray: the window is minimized instead." )
                         : start_window_screen.windowsTray ? qsTr( "Windows may keep the icon under the ^ arrow, out of sight." ) : ""
            enabled: !startWindowSetting.locked
            checked: start_window_screen.start === "tray"
            onClicked: startWindowSetting.start = "tray"
          }
        }
      }
    }
  }
}
