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

// Shown by Main.qml instead of everything else while
// appController.databaseOpenFailure is "restorePending": BeeBEEP was
// started with a backup to restore (`--restore-backup`) whose file has a
// password, and nothing of the data folder is opened until it is typed --
// nothing reaches the network either.
// - Restore hands the password to backupRestoreController (by move, the
//   field cleared); a wrong one says so under the field and the person
//   types again; a file refused for good (damaged, newer, too little space)
//   says why and leaves Cancel only.
// - A restore that ended, and Cancel, start BeeBEEP again
//   (backupRestoreController.relaunchRequested(), Main.cpp): restored, or
//   with nothing moved.
Item
{
  id: backup_restore_screen

  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"
  /** The password in the field: what the console's "restore" types, for the screenshots of the guides. */
  property alias typedPassword: password_row.text
  /** Set true, Restore is pressed, as a click on it would (the console's "restore", after typedPassword); back to false at once. */
  property bool restoreAsked: false
  onRestoreAskedChanged:
  {
    if( !restoreAsked )
      return
    restoreAsked = false
    tryRestore()
  }

  Component.onCompleted: consoleGuiController.restoreScreen = backup_restore_screen

  function tryRestore()
  {
    if( !restore_button.enabled )
      return
    const password = password_row.text
    password_row.text = ""
    backupRestoreController.restore( password )
  }

  Item
  {
    id: restore_safe_area
    anchors.fill: parent
  }

  Flickable
  {
    id: flickable
    objectName: "backupRestoreFlickable"
    anchors.top: parent.top
    anchors.bottom: restore_bar.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.leftMargin: restore_safe_area.SafeArea.margins.left
    anchors.rightMargin: restore_safe_area.SafeArea.margins.right
    contentWidth: width
    contentHeight: content_column.implicitHeight + 48 + restore_safe_area.SafeArea.margins.top
    clip: true
    ScrollBar.vertical: PageScrollBar { flickable: flickable }

    ColumnLayout
    {
      id: content_column
      x: 16
      y: 24 + restore_safe_area.SafeArea.margins.top
      width: parent.width - 32
      spacing: 18

      Rectangle
      {
        Layout.alignment: Qt.AlignHCenter
        width: 72
        height: 72
        radius: 36
        color: theme.warningBannerColor

        Icon
        {
          anchors.centerIn: parent
          name: "lock"
          size: 34
          color: theme.warningColor
        }
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Accessible.role: Accessible.Heading
        text: qsTr( "Restore from a backup file" )
        font.bold: true
        font.pointSize: theme.fontSizeTitle
        color: theme.textPrimaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }

      PlainLabel
      {
        Layout.fillWidth: true
        Layout.topMargin: -8
        text: qsTr( "Your current data is set aside, not deleted." )
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }

      // enter: Restore, through the Connections on its field below
      FieldRow
      {
        id: password_row
        objectName: "backupRestorePasswordRow"
        Layout.fillWidth: true
        Layout.maximumWidth: 480
        Layout.alignment: Qt.AlignHCenter
        label: qsTr( "Password" )
        accessibleName: qsTr( "Password" )
        secret: true
        showDivider: false
        enabled: backupRestoreController.canTry && !backupRestoreController.busy
        // A wrong password is said under the field it was typed in.
        errorText: backupRestoreController.canTry ? backupRestoreController.sentence : ""
        Component.onCompleted: password_row.field.forceActiveFocus()
        Connections
        {
          target: password_row.field
          function onAccepted() { backup_restore_screen.tryRestore() }
        }
      }

      // A file refused for good: why, and only Cancel is left.
      PlainLabel
      {
        objectName: "backupRestoreRefusal"
        Layout.fillWidth: true
        visible: !backupRestoreController.canTry && text !== ""
        text: backupRestoreController.canTry ? "" : backupRestoreController.sentence
        color: theme.dangerColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        Accessible.role: Accessible.AlertMessage
      }

      BusyIndicator
      {
        objectName: "backupRestoreBusy"
        Layout.alignment: Qt.AlignHCenter
        visible: running
        running: backupRestoreController.busy
        Accessible.name: qsTr( "Restore from a backup file" )
      }
    }
  }

  // Each answer said to a screen reader too: a wrong password looks otherwise like a press that did nothing.
  Connections
  {
    target: backupRestoreController
    function onStateChanged()
    {
      if( backupRestoreController.sentence !== "" )
        restore_button.Accessible.announce( backupRestoreController.sentence, Accessible.Assertive )
      if( backupRestoreController.canTry && !backupRestoreController.busy )
        password_row.field.forceActiveFocus()
    }
  }

  // Cancel beside Restore, pinned at the bottom; after the content in the tree, so Tab reaches them last, as they are seen.
  PinnedActionBar
  {
    id: restore_bar
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    height: implicitHeight
    readableWidth: 480

    ActionButton
    {
      objectName: "backupRestoreCancelButton"
      Layout.fillWidth: true
      wide: true
      kind: "outlined"
      text: qsTr( "Cancel" )
      enabled: !backupRestoreController.busy
      onClicked: backupRestoreController.cancel()
    }

    ActionButton
    {
      id: restore_button
      objectName: "backupRestoreButton"
      Layout.fillWidth: true
      wide: true
      kind: "filled"
      text: qsTr( "Restore" )
      enabled: backupRestoreController.canTry && !backupRestoreController.busy && password_row.composedText.length > 0
      onClicked: backup_restore_screen.tryRestore()
    }
  }
}
