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

// The automatic download limit, pushed from SettingsPreferencesScreen.qml's "Download
// automatically" row: files from a peer that counts as a Contact download
// by themselves up to this size, bigger ones and every file from anyone
// else wait. A few ready sizes, the platform default tagged, and a custom
// size typed in MB (stored as MiB, FileTransfer/AutoAcceptMaxSizeMiB).
// Applies instantly, like every choice in Settings; a typed size when the
// field is confirmed.
Item
{
  id: auto_download_screen

  readonly property var presetSizes: [ 0, 5, 20, 100 ]
  property bool customSelected: presetSizes.indexOf( appController.autoAcceptMaxSizeMiB ) < 0

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Download automatically" )
      onBackRequested: auto_download_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, auto_download_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "Files from your contacts start downloading right away up to this size; bigger ones wait for you. Files from people who aren't your contacts always wait. Voice messages always download." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: auto_download_screen.presetSizes

            delegate: ChoiceRow
            {
              title: modelData === 0 ? qsTr( "Any size" ) : qsTr( "Up to %1 MB" ).arg( modelData )
              isDefault: modelData === appController.defaultAutoAcceptMaxSizeMiB
              checked: !auto_download_screen.customSelected && appController.autoAcceptMaxSizeMiB === modelData
              onClicked:
              {
                auto_download_screen.customSelected = false
                appController.updateAutoAcceptMaxSizeMiB( modelData )
              }
            }
          }

          ChoiceRow
          {
            title: qsTr( "Custom size" )
            checked: auto_download_screen.customSelected
            onClicked:
            {
              auto_download_screen.customSelected = true
              custom_size_field.forceActiveFocus()
            }
          }

          // The typed size, only while "Custom size" is picked; lined up
          // under that option's title.
          Item
          {
            property bool showDivider: false
            property bool dividerHooked: false

            Layout.fillWidth: true
            visible: auto_download_screen.customSelected
            implicitHeight: custom_size_row.implicitHeight + 14

            RowLayout
            {
              id: custom_size_row
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.top: parent.top
              anchors.leftMargin: 14 + 22 + 14
              anchors.rightMargin: 14
              spacing: 8

              TextField
              {
                id: custom_size_field
                Layout.preferredWidth: 110
                text: auto_download_screen.customSelected && appController.autoAcceptMaxSizeMiB > 0 ? appController.autoAcceptMaxSizeMiB : ""
                placeholderText: "250"
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoFullscreen
                validator: IntValidator { bottom: 1; top: 1048576 }
                onEditingFinished:
                {
                  if( acceptableInput )
                    appController.updateAutoAcceptMaxSizeMiB( parseInt( text ) )
                }
              }

              Label
              {
                textFormat: Text.PlainText
                text: qsTr( "MB" ) // fits: a unit after the number field
                color: theme.textSecondaryColor
              }

              Item { Layout.fillWidth: true }
            }
          }
        }
      }
    }
  }
}
