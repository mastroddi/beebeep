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

// What a click on an attachment says when its file is gone: moved or
// deleted.
// Names the file and where it was, so the person can look for it, and --
// on a computer, while that folder is still there -- "Show folder"
// opens it in the file manager: a file moved or renamed is often right
// beside. A ConfirmDialog with "OK" in place of Cancel: a notice, whose
// only verb is "Show folder". The caller sets the properties, centers it
// and opens it.
ConfirmDialog
{
  id: attachment_gone_dialog

  /** The attachment's own file name. */
  property string fileName: ""
  /** Where its file was last known; empty when no path was ever known here. */
  property string lastPath: ""
  /** The folder it was in, while that folder exists; empty otherwise (no "Show folder"). */
  property string lastFolder: ""

  /** "Show folder" was chosen: the caller opens lastFolder. */
  signal showFolderRequested()

  readonly property bool canShowFolder: lastFolder.length > 0 && Qt.platform.os !== "android" && Qt.platform.os !== "ios"

  heading: qsTr( "The file is no longer available" )
  cancelText: qsTr( "OK" )
  actions: ConfirmAction
  {
    visible: attachment_gone_dialog.canShowFolder
    text: qsTr( "Show folder" )
    accessibleName: qsTr( "Show the folder the file was in" )
    onTriggered: attachment_gone_dialog.showFolderRequested()
  }

  ColumnLayout
  {
    width: attachment_gone_dialog.availableWidth
    spacing: 8

    PlainLabel
    {
      objectName: "attachmentGoneText"
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: attachment_gone_dialog.lastPath.length > 0
        //: %1 the file's name; the path where it was follows on its own line.
        ? qsTr( "\"%1\" is no longer where it was:" ).arg( attachment_gone_dialog.fileName )
        : qsTr( "\"%1\" is no longer on this device." ).arg( attachment_gone_dialog.fileName )
    }

    // The path on its own lines, broken anywhere: a path has no spaces to
    // wrap at. Selectable, to copy it into a file manager.
    TextEdit
    {
      objectName: "attachmentGonePath"
      Layout.fillWidth: true
      visible: attachment_gone_dialog.lastPath.length > 0
      readOnly: true
      selectByMouse: true
      wrapMode: TextEdit.WrapAnywhere
      text: attachment_gone_dialog.lastPath
      font.pointSize: theme.fontSizeCaption
      color: theme.textSecondaryColor
      selectionColor: theme.accentColor
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }
  }
}
