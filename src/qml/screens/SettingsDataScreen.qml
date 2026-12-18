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
import "../components/DateTimeFormat.js" as DateTimeFormat
import "../components/KeepMessagesText.js" as KeepMessagesText

// Settings > Data: what BeeBEEP keeps of the person's data, and the way to
// it, in this order: how long the messages are kept, backup and restore,
// the two folders, the Archive.
// **One list of rows** (rows below): a row is added by one line there. Back
// up... and Restore from a backup file..., a computer's only, are
// appActions' own, as the File menu has them; so are the two folders. The Archive lists what BeeBEEP set
// aside instead of deleting (set-aside/ in the data folder), each entry by
// its date and why; only the person deletes one, after a confirmation.
SettingsPage
{
  id: data_page
  objectName: "settingsData"
  title: qsTr( "Data" )

  /** A phone or a tablet: no folder to open. */
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  /** The page's rows, in order. */
  readonly property var rows: [
    { key: "keepMessagesRow", shown: true },
    { key: "backUpRow", shown: appActions.backupAvailable },
    { key: "restoreBackupRow", shown: appActions.backupAvailable },
    { key: "openResourceFolderRow", shown: !data_page.isMobile },
    { key: "openDataFolderRow", shown: !data_page.isMobile },
    { key: "archiveRow", shown: appController.archiveEntries.length > 0 }
  ]

  /** The entry the confirmation is about. */
  property string pendingEntry: ""

  /** Why an entry was kept, as the person reads it. */
  function reasonText( reason )
  {
    switch( reason )
    {
    case "newKeys": return qsTr( "Kept when you started with new keys" )
    case "startFresh": return qsTr( "Kept when you started fresh" )
    case "restore": return qsTr( "Kept when you restored a backup" )
    case "secretsUnreadable": return qsTr( "Kept because the saved keys could not be read" )
    }
    return ""
  }

  function shown( key )
  {
    for( let index = 0; index < data_page.rows.length; ++index )
      if( data_page.rows[ index ].key === key )
        return data_page.rows[ index ].shown
    return false
  }

  // How long the messages stay on this device, for every chat without a choice of its own.
  SettingsSection
  {
    objectName: "keepMessagesSection"
    Layout.fillWidth: true

    SettingsRow
    {
      objectName: "keepMessagesRow"
      iconName: "clock"
      lockedByAdministrator: keepMessagesController.locked
      title: qsTr( "Auto-delete messages" )
      value: KeepMessagesText.choiceName( keepMessagesController.rule )
      navigates: !keepMessagesController.locked
      onClicked: data_page.StackView.view.push( Qt.resolvedUrl( "KeepMessagesScreen.qml" ) )
    }
  }

  // The backup's two entry points, as the File menu has them: a computer's only.
  SettingsSection
  {
    objectName: "backupSection"
    Layout.fillWidth: true
    visible: data_page.shown( "backUpRow" ) || data_page.shown( "restoreBackupRow" )

    SettingsRow
    {
      objectName: "backUpRow"
      visible: data_page.shown( "backUpRow" )
      navigates: true // an action: a button for the keyboard and the assistive tools
      showsChevron: false // a dialog, not a page
      iconName: appActions.backUp.iconName
      title: appActions.backUp.text
      enabled: appActions.backUp.enabled
      onClicked: appActions.backUp.trigger()
    }

    SettingsRow
    {
      objectName: "restoreBackupRow"
      visible: data_page.shown( "restoreBackupRow" )
      navigates: true
      showsChevron: false
      iconName: appActions.restoreBackup.iconName
      title: appActions.restoreBackup.text
      enabled: appActions.restoreBackup.enabled
      showDivider: false
      onClicked: appActions.restoreBackup.trigger()
    }
  }

  // The two folders, a computer's only, each row over its AppAction: its words, its icon, whether it may run now.
  // **Here, with the person's data**, not in Help: both are where BeeBEEP keeps things, and Help is for when
  // something goes wrong. They left the menu bar Windows and Linux no longer have.
  SettingsSection
  {
    objectName: "foldersSection"
    Layout.fillWidth: true
    visible: data_page.shown( "openResourceFolderRow" ) || data_page.shown( "openDataFolderRow" )

    SettingsRow
    {
      objectName: "openResourceFolderRow"
      visible: data_page.shown( "openResourceFolderRow" )
      navigates: true // an action: a button for the keyboard and the assistive tools
      showsChevron: false // it opens no page of ours
      iconName: appActions.openResourceFolder.iconName
      title: appActions.openResourceFolder.text
      enabled: appActions.openResourceFolder.enabled
      onClicked: appActions.openResourceFolder.trigger()
    }

    SettingsRow
    {
      objectName: "openDataFolderRow"
      navigates: true // an action: a button for the keyboard and the assistive tools
      showsChevron: false // it opens no page of ours
      iconName: appActions.openDataFolder.iconName
      title: appActions.openDataFolder.text
      enabled: appActions.openDataFolder.enabled
      showDivider: false
      onClicked: appActions.openDataFolder.trigger()
    }
  }

  SettingsSection
  {
    objectName: "archiveSection"
    Layout.fillWidth: true
    visible: data_page.shown( "archiveRow" )

    SettingsRow
    {
      objectName: "archiveRow"
      iconName: "folder"
      //: Settings > Data: what BeeBEEP kept instead of deleting it.
      title: qsTr( "Archive" )
      subtitle: qsTr( "Copies of your data that BeeBEEP kept instead of deleting them. Delete them when you no longer need them." )
    }

    Repeater
    {
      model: appController.archiveEntries

      SettingsRow
      {
        required property var modelData
        required property int index
        objectName: "archiveEntry" + index
        title: DateTimeFormat.dateAndTime( modelData.when )
        subtitle: data_page.reasonText( modelData.reason )
        showDivider: index < appController.archiveEntries.length - 1
        trailing: ActionButton
        {
          objectName: "archiveDelete" + index
          kind: "danger"
          text: qsTr( "Delete" )
          Accessible.name: qsTr( "Delete" ) + ", " + DateTimeFormat.dateAndTime( modelData.when )
          onClicked:
          {
            data_page.pendingEntry = modelData.name
            delete_entry_dialog.open()
          }
        }
      }
    }
  }

  ConfirmDialog
  {
    id: delete_entry_dialog
    objectName: "archiveDeleteEntryDialog"
    anchors.centerIn: parent
    width: Math.min( data_page.width * 0.9, 360 )
    heading: qsTr( "Delete this data? It cannot be recovered." )
    actions: ConfirmAction
    {
      text: qsTr( "Delete" )
      destructive: true
      onTriggered: appController.deleteArchiveEntry( data_page.pendingEntry )
    }
  }
}
