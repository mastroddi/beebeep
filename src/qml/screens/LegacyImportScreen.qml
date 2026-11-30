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
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"

// "Import from BeeBEEP 5.x", opened by AppsScreen.qml's import row and by
// the File menu (Shell.showLegacyImport()): search this computer's usual
// places, or pick the old executable's or data folder by hand, then the
// report of what legacyImportController.importFrom() merged in, which
// comes back with importFinished(): while it runs, the two rows wait and a
// busy indicator says so. Desktop only, like the row and the menu entry
// that open it.
Item
{
  id: legacy_import_screen
  objectName: "legacyImportScreen" // Shell.showLegacyImport() finds it on top

  // The last report, as legacyImportController.importFinished() gave it; empty until the first attempt ends.
  property var report: ( {} )
  readonly property bool hasReport: Object.keys( legacy_import_screen.report ).length > 0

  function runImport( folder )
  {
    legacyImportController.importFrom( folder )
  }

  Connections
  {
    target: legacyImportController
    function onImportFinished( report ) { legacy_import_screen.report = report }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Import from BeeBEEP 5.x" )
      onBackRequested: legacy_import_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, legacy_import_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 16

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "Brings the contacts, the groups and the missing parts of your profile over from an older BeeBEEP on this computer, and its saved chats, which you read in the Archive. Nothing already here is changed." )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Where to look" )

          SettingsRow
          {
            iconName: "search"
            title: qsTr( "Search this computer" )
            subtitle: qsTr( "The usual folders of a BeeBEEP 5.x installation." )
            navigates: true
            enabled: !legacyImportController.importing
            onClicked: legacy_import_screen.runImport( "" )
          }

          SettingsRow
          {
            iconName: "file"
            title: qsTr( "Choose a folder…" )
            subtitle: qsTr( "The old BeeBEEP's own folder, or its data folder." )
            navigates: true
            showDivider: false
            enabled: !legacyImportController.importing
            onClicked: folder_dialog.open()
          }
        }

        BusyIndicator
        {
          Layout.alignment: Qt.AlignHCenter
          running: legacyImportController.importing
          visible: running
          Accessible.name: qsTr( "Importing" )
        }

        NoticeBar
        {
          card: true
          visible: legacy_import_screen.hasReport && !legacyImportController.importing
          warning: legacy_import_screen.hasReport && !legacy_import_screen.report.found
          text: legacy_import_screen.hasReport ? legacy_import_screen.report.summary : ""
        }
      }
    }
  }

  FolderDialog
  {
    id: folder_dialog
    title: qsTr( "Choose the old BeeBEEP folder" )
    onAccepted: legacy_import_screen.runImport( selectedFolder.toString() )
  }
}
