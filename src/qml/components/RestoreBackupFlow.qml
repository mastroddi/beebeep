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

// "Restore from a backup file...", the one road of every entry point (the
// Shell, the welcome, the recovery screen): the file picked, its header
// read by backupRestoreStarter, then either why it cannot be restored --
// damaged, or made by a newer BeeBEEP, said at once -- or the confirmation,
// whose Restore starts BeeBEEP again to restore it. **Nothing is restored
// here**: the start does it, before any database opens. A host makes one
// and calls start(); the dialogs centre on the window's overlay.
Item
{
  id: restore_flow

  /** Opens the file picker: the first step. */
  function start() { file_dialog.open() }

  /** Every dialog of the flow closed: the console's next screen is not hidden under one. */
  function closeAll()
  {
    file_dialog.close()
    refusal_dialog.close()
    confirm_dialog.close()
  }

  /**
   * A file's absolute path set here is picked as if chosen in the file
   * picker: the console's "backup/restore", for the screenshots of the
   * guides. Back to empty at once.
   */
  property string pickedFile: ""
  onPickedFileChanged:
  {
    if( pickedFile.length === 0 )
      return
    const path = pickedFile.replace( /\\/g, "/" )
    pickedFile = ""
    restore_flow.picked( path.startsWith( "/" ) ? "file://" + path : "file:///" + path )
  }

  FileDialog
  {
    id: file_dialog
    objectName: "restoreBackupFileDialog"
    title: qsTranslate( "BackupRestoreScreen", "Restore from a backup file" )
    nameFilters: [ qsTr( "BeeBEEP backups (*.beebackup)" ) ]
    onAccepted: restore_flow.picked( selectedFile )
  }

  /** The file the person chose: refused at once, or asked to confirm. A test calls it with a file of its own. */
  function picked( file_url )
  {
    if( backupRestoreStarter.pick( file_url ) )
      confirm_dialog.open()
    else
      refusal_dialog.open()
  }

  // The file cannot be restored: sentence 8 or 9, and OK.
  ConfirmDialog
  {
    id: refusal_dialog
    objectName: "restoreBackupRefusalDialog"
    kind: ConfirmDialog.Warning
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( parent ? parent.width * 0.9 : 360, 360 )
    heading: qsTranslate( "BackupRestoreScreen", "Restore from a backup file" )
    cancelText: qsTranslate( "AttachmentGoneDialog", "OK" )

    PlainLabel
    {
      objectName: "restoreBackupRefusalText"
      width: refusal_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: backupRestoreStarter.refusal
    }
  }

  // Sentence 7, the file's name, what happens next; Restore starts BeeBEEP again.
  ConfirmDialog
  {
    id: confirm_dialog
    objectName: "restoreBackupConfirmDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min( parent ? parent.width * 0.9 : 360, 360 )
    heading: qsTranslate( "BackupRestoreScreen", "Restore from a backup file" )
    actions: ConfirmAction
    {
      text: qsTranslate( "BackupRestoreScreen", "Restore" )
      enabled: backupRestoreStarter.canConfirm // never while a backup is being made: starting again would end it
      onTriggered: backupRestoreStarter.confirm()
    }

    PlainLabel
    {
      objectName: "restoreBackupFileNameText"
      width: confirm_dialog.availableWidth
      wrapMode: Text.Wrap // a file's name may have no space to break at
      font.bold: true
      text: backupRestoreStarter.fileName
    }

    PlainLabel
    {
      objectName: "restoreBackupSetAsideText"
      width: confirm_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTranslate( "BackupRestoreScreen", "Your current data is set aside, not deleted." )
    }

    PlainLabel
    {
      objectName: "restoreBackupRestartText"
      width: confirm_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "BeeBEEP closes and starts again by itself to restore it." )
    }
  }
}
