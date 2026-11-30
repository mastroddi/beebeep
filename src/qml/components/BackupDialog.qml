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

// The backup's dialog: what the person reads, top to bottom -- why a backup
// (BeeBEEP has no server), where the file goes and its name, the password
// with its meter and what an empty or a typed one means, the voice notes
// and previews it leaves out while beecache.db is not open -- then "Back
// up". **The name shown is the name written** (BackupController::refresh()
// on opening, " (1)" when the moment's name is taken). Starting opens
// BackupSheet, which follows the export to its end; the typed password is
// cleared from the field as soon as it is handed over.
ConfirmDialog
{
  id: backup_dialog
  objectName: "backupDialog"

  /** The sheet that follows the export, given by the host. */
  property var sheet: null
  /** The password in the field: what the console's "backup" types, for the screenshots of the guides. */
  property alias typedPassword: password_row.text
  /** Set true, "Back up" is pressed, as a click on it would (the console's "backup", after typedPassword); back to false at once. */
  property bool startAsked: false
  onStartAskedChanged:
  {
    if( !startAsked )
      return
    startAsked = false
    backup_dialog.close() // as a verb closes the dialog before its own onTriggered
    back_up_action.trigger()
  }

  heading: qsTr( "Back up" )

  // **A path breaks only after a folder**: a zero-width space after each separator, a word joiner after a colon or a
  // hyphen, in the text shown only -- "saved in C:" with "\Users\..." on the next line read as two things.
  function breakablePath( text )
  {
    return text.replace( /[\\/]/g, "$&\u200B" ).replace( /[:-]/g, "$&\u2060" )
  }
  anchors.centerIn: Overlay.overlay
  width: Math.min( parent ? parent.width * 0.9 : 360, 420 )

  onAboutToShow:
  {
    backupController.refresh()
    password_row.text = ""
  }

  actions: ConfirmAction
  {
    id: back_up_action
    icon.name: "file"
    text: qsTr( "Back up" )
    onTriggered:
    {
      const password = password_row.text
      password_row.text = ""
      backupController.start( password )
      if( backup_dialog.sheet )
        backup_dialog.sheet.open()
    }
  }

  PlainLabel
  {
    objectName: "backupWhyText"
    width: backup_dialog.availableWidth
    wrapMode: Text.WordWrap
    text: qsTr( "BeeBEEP has no server: your messages live only on your devices. The only way not to lose them is a backup." )
  }

  // Where the file goes: the label, the folder, the file's name, then Change.
  ColumnLayout
  {
    objectName: "backupFolderRow"
    width: backup_dialog.availableWidth
    spacing: 2

    PlainLabel
    {
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      font.bold: true
      text: qsTr( "Save in" )
    }

    PlainLabel
    {
      objectName: "backupFolderText"
      Layout.fillWidth: true
      wrapMode: Text.Wrap // a path has no spaces: it breaks after a folder, anywhere only when one is too long
      text: backup_dialog.breakablePath( backupController.folderShown )
      Accessible.name: backupController.folderShown
    }

    PlainLabel
    {
      objectName: "backupFileNameText"
      Layout.fillWidth: true
      wrapMode: Text.Wrap
      opacity: 0.8
      text: backupController.fileName
    }

    ActionButton
    {
      objectName: "backupChangeFolderButton"
      text: qsTr( "Change..." )
      onClicked: folder_dialog.open()
    }
  }

  // enter: nothing, by decision: "Back up" is read after the sentences under the field, which say what the password means
  FieldRow
  {
    id: password_row
    objectName: "backupPasswordRow"
    width: backup_dialog.availableWidth
    label: qsTr( "Password" )
    accessibleName: qsTr( "Password" )
    secret: true
    showDivider: false
  }

  PasswordMeter
  {
    objectName: "backupPasswordMeter"
    width: backup_dialog.availableWidth
    password: password_row.text
    wanted: password_row.text.length > 0
  }

  PlainLabel
  {
    objectName: "backupPasswordText"
    width: backup_dialog.availableWidth
    wrapMode: Text.WordWrap
    text: password_row.text.length === 0
          ? qsTr( "Without a password, anyone who has this file can read your messages and use your identity." )
          : qsTr( "Keep this password safe: without it the file cannot be opened, and nobody can recover it." )
  }

  PlainLabel
  {
    objectName: "backupWithoutCacheText"
    width: backup_dialog.availableWidth
    visible: appController.cacheUnavailable
    wrapMode: Text.WordWrap
    text: qsTr( "This backup will save your preferences, users and messages, without voice messages and picture previews." )
  }

  FolderDialog
  {
    id: folder_dialog
    currentFolder: backupController.folderUrl
    onAccepted: backupController.setFolder( selectedFolder )
  }
}
