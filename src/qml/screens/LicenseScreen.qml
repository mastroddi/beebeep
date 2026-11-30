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

// One third-party component's full license text, pushed from
// CreditsScreen.qml's "Third-party software" rows with that row's
// ThirdPartyComponents entry.
//
// **Deliberately the whole text, not an excerpt plus a web link**: LGPL 3,
// Apache 2.0, BSD and the OFL all ask for the license itself to travel with
// the program, and the texts are already in the resources, so this works
// offline too. The web page is offered on top for whoever prefers it.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item
{
  id: license_screen

  // A ThirdPartyComponents entry: name, version, license, url, licenseText.
  property var component: ({})

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: license_screen.component.version ? license_screen.component.name + " " + license_screen.component.version
                                              : license_screen.component.name
      subtitle: license_screen.component.license
      onBackRequested: license_screen.StackView.view.back()
    }

    Flickable
    {
      id: license_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 48
      clip: true
      ScrollBar.vertical: ScrollBar {}

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, license_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 24
        spacing: 16

        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            iconName: "info"
            title: qsTr( "License web page" )
            navigates: true
            onClicked: Qt.openUrlExternally( license_screen.component.url ) // own: a component's licence page, built in
          }
        }

        Rectangle
        {
          Layout.fillWidth: true
          implicitHeight: license_text.implicitHeight + 32
          radius: theme.cardRadius
          color: theme.surfaceColor
          border.width: 1
          border.color: theme.dividerColor

          TextEdit
          {
            id: license_text
            x: 16
            y: 16
            width: parent.width - 32
            readOnly: true
            selectByMouse: true
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            text: license_screen.component.licenseText || ""
            font.pointSize: theme.fontSizeCaption
            color: theme.textPrimaryColor
            selectionColor: theme.accentColor
            selectedTextColor: theme.textOnAccentColor
          }
        }
      }
    }
  }
}
