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

// The light/dark choice, pushed from SettingsAppearanceScreen.qml's "Theme" row:
// System follows the OS's own setting live, Light/Dark pin one
// palette. Persisted by themeController itself (Appearance/Theme) and
// applied the moment a row is tapped -- this very page recolors under
// the finger.
Item
{
  id: theme_mode_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Theme" )
      onBackRequested: theme_mode_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, theme_mode_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: [
              { mode: "System", title: qsTr( "Follow the system theme" ),
                description: qsTr( "Light or dark, whichever the device is set to, and switches along with it." ) },
              { mode: "Light", title: qsTr( "Light" ), description: "" },
              { mode: "Dark", title: qsTr( "Dark" ), description: "" }
            ]

            delegate: ChoiceRow
            {
              title: modelData.title
              description: modelData.description
              isDefault: modelData.mode === "System"
              checked: themeController.themeMode === modelData.mode
              onClicked: themeController.themeMode = modelData.mode
            }
          }
        }
      }
    }
  }
}
