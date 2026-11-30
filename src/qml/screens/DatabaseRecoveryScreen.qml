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

// Shown by Main.qml instead of Shell/FirstRunScreen whenever
// appController.databaseOpenFailure is not "" -- the database did not
// open, for one of three reasons, each with its own content here:
// - "wrongPassword": the file exists but the key this installation has
//   does not open it. **Nobody types a database password** (the only one
//   typed by hand is the network password), so there is nothing to ask:
//   the ways out are to start fresh (appController.startFreshDatabase():
//   the old file renamed aside, never deleted) or, on a computer, Quit.
// - "newerBuild": a later BeeBEEP wrote it; the way out is that version,
//   from the download page.
// - "cannotOpen": the file or its folder cannot be opened here (a network
//   drive gone, no space, no rights); the way out is to fix that and try
//   again (appController.retryDatabaseOpen()).
// **Deliberately no fresh start but for a wrong password**: the other two
// files may be perfectly good.
// **Restore from a backup file... only for a wrong or a missing key**, on a
// computer: a newer build's data is good, and a folder that cannot be opened
// is one the restore refuses too.
// Main.qml's Loader reacts to databaseOpenFailure turning "" (a
// successful retry or a fresh start) and swaps away on its own; this
// screen does not navigate anywhere itself.
Item
{
  id: database_recovery_screen

  readonly property string failure: appController.databaseOpenFailure
  readonly property bool newerBuild: failure === "newerBuild"
  readonly property bool cannotOpen: failure === "cannotOpen"
  readonly property bool keyMissing: failure === "keyMissing" // the secrets do not open with this computer's key: the person answers
  readonly property bool wrongPassword: !newerBuild && !cannotOpen && !keyMissing // the screen's first case, and the one shown for a word it does not know
  readonly property bool isMobile: Qt.platform.os === "android" || Qt.platform.os === "ios"

  // The screen's safe area, read on this full-size sibling, never on the
  // root: a reader may not be an ancestor of another (the pinned bar reads
  // its own), or the one below copies the one above's stale zero when the
  // screen enters the window.
  Item
  {
    id: recovery_safe_area
    anchors.fill: parent
  }

  // Full-screen and outside Shell, so this screen takes the safe-area
  // insets itself: left/right as a margin on the Flickable, the top inside
  // the scrolled content so the background still reaches the edge; the
  // pinned bar keeps clear of the bottom and the sides by itself. Read on
  // recovery_safe_area, never on the column the margin positions (a
  // binding loop).
  Flickable
  {
    id: flickable
    objectName: "databaseRecoveryFlickable"
    anchors.top: parent.top
    anchors.bottom: recovery_bar.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.leftMargin: recovery_safe_area.SafeArea.margins.left
    anchors.rightMargin: recovery_safe_area.SafeArea.margins.right
    contentWidth: width
    contentHeight: content_column.implicitHeight + 48 + recovery_safe_area.SafeArea.margins.top
    clip: true
    ScrollBar.vertical: PageScrollBar { flickable: flickable }

    ColumnLayout
    {
      id: content_column
      x: 16
      y: 24 + recovery_safe_area.SafeArea.margins.top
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
          name: database_recovery_screen.wrongPassword || database_recovery_screen.keyMissing ? "lock" : database_recovery_screen.newerBuild ? "info" : "alert"
          size: 34
          color: theme.warningColor
        }
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Accessible.role: Accessible.Heading
        text: database_recovery_screen.wrongPassword ? qsTr( "Can't unlock your data" )
          //: The title of the screen shown when the data on this device was saved by a later version of BeeBEEP. %1 is BeeBEEP.
          : database_recovery_screen.newerBuild ? qsTr( "Your data was saved by a newer version of %1" ).arg( Qt.application.name )
          //: The title of the screen shown when the secrets file does not open with this computer's key (the data folder came from another computer, or the system keyring lost BeeBEEP's entry).
          : database_recovery_screen.keyMissing ? qsTr( "This computer does not have the key that unlocks your data." )
          //: The title of the screen shown when the file of the data cannot be opened in its folder. %1 is BeeBEEP.
          : qsTr( "%1 cannot open your data here" ).arg( Qt.application.name )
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
        text: database_recovery_screen.wrongPassword
          //: The recovery screen when the data does not open with the key BeeBEEP has. %1 is BeeBEEP.
          ? qsTr( "%1 cannot open your data with the key it has. Your data has not been changed." ).arg( Qt.application.name )
          : database_recovery_screen.keyMissing
          //: "Leave everything as it is" and "Start with new keys" are the two buttons below.
          //: Names the buttons 'Leave everything as it is' and 'Start with new keys': use exactly those buttons' translations.
          ? qsTr( "Your messages and contacts are still here, but they open only with the key kept in the system keyring of the computer where they were made. Leave everything as it is to try again later, for example after restoring that keyring. Start with new keys to begin again on this computer: your old data is set aside, not deleted, and the people you write to will see that your key has changed." )
          : database_recovery_screen.newerBuild
          ? qsTr( "This copy of %1 is older than the one that last saved your data, and cannot open it without putting it at risk. Install the latest version of %1 to get back in. Nothing has been changed." ).arg( Qt.application.name )
          : database_recovery_screen.isMobile
          ? qsTr( "%1 cannot open the file that holds your data. Your data has not been changed. Free some space on this device, then try again." ).arg( Qt.application.name )
          //: Followed by the folder's path on its own line, then by what to check.
          : qsTr( "%1 cannot open the file that holds your data, in this folder:" ).arg( Qt.application.name )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }

      // The folder, copied as it is read: what a person tells whoever looks after the computer.
      SettingsSection
      {
        Layout.fillWidth: true
        visible: database_recovery_screen.cannotOpen && !database_recovery_screen.isMobile

        // **Not a SettingsRow**: a path is one long word, which a row's title keeps whole; here it breaks anywhere.
        RowLayout
        {
          id: folder_row
          objectName: "databaseFolderRow"
          readonly property string title: appController.databaseFolder
          Layout.fillWidth: true
          Layout.margins: 12
          spacing: 12

          Icon
          {
            Layout.alignment: Qt.AlignVCenter
            name: "folder"
            color: theme.textSecondaryColor
          }

          PlainLabel
          {
            Layout.fillWidth: true
            text: folder_row.title
            color: theme.textPrimaryColor
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WrapAnywhere
          }

          IconButton
          {
            objectName: "copyDatabaseFolderButton"
            Layout.alignment: Qt.AlignVCenter
            subtle: true
            name: "copy"
            text: qsTr( "Copy" ) // the accessible name and the tooltip: the picture's word
            Accessible.description: folder_row.title
            onClicked:
            {
              clipboardController.setText( folder_row.title )
              confirm( qsTr( "Copied" ) )
            }
          }
        }
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: database_recovery_screen.cannotOpen && !database_recovery_screen.isMobile
        text: qsTr( "Your data has not been changed. Check that you can write to this folder, that the disk has free space and, if the folder is on a network drive, that the drive is connected, then try again." )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.topMargin: 16
        visible: database_recovery_screen.wrongPassword
        //: Above "Start fresh instead", on the recovery screen when the data does not open with the key BeeBEEP has.
        text: qsTr( "You can start over with new, empty data: your old data is set aside, not deleted." )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }
    }
  }

  // "Try again" refused: said to a screen reader -- else a refusal looks like a press that did nothing.
  Connections
  {
    target: appController
    enabled: database_recovery_screen.cannotOpen
    function onDatabaseRetryRefused()
    {
      try_again_button.Accessible.announce( qsTr( "%1 still cannot open your data." ).arg( Qt.application.name ), Accessible.Assertive )
    }
  }

  // The ways on, pinned at the bottom: starting fresh, outlined in
  // the danger colour, beside Quit. After the content in the tree, so
  // Tab reaches them last, as they are seen.
  PinnedActionBar
  {
    id: recovery_bar
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    height: implicitHeight
    readableWidth: 480

    ActionButton
    {
      objectName: "startFreshButton"
      visible: database_recovery_screen.wrongPassword
      Layout.fillWidth: true
      wide: true
      kind: "danger"
      iconName: "trash"
      text: qsTr( "Start fresh instead" )
      onClicked: start_fresh_dialog.open()
    }

    // A backup instead of the data that does not open: BeeBEEP starts again on it -- from the missing key with new
    // keys first, since no store is open to restore into (backupRestoreStarter). A computer's only.
    ActionButton
    {
      objectName: "databaseRestoreBackupButton"
      visible: appActions.backupAvailable && ( database_recovery_screen.keyMissing || database_recovery_screen.wrongPassword )
      Layout.fillWidth: true
      wide: true
      kind: "outlined"
      iconName: appActions.restoreBackup.iconName
      text: appActions.restoreBackup.text
      onClicked: recovery_restore_flow.start()
    }

    // Quit beside the way on: a computer's window has nothing else to do here; a phone leaves an app by itself.
    ActionButton
    {
      objectName: "databaseQuitButton"
      visible: !database_recovery_screen.isMobile
      Layout.fillWidth: true
      wide: true
      kind: "outlined"
      iconName: appActions.quit.iconName
      //: Quits and changes nothing: the screen shown when this computer does not have the key of the data.
      text: database_recovery_screen.keyMissing ? qsTr( "Leave everything as it is" ) : appActions.quit.text
      enabled: appActions.quit.enabled
      onClicked: appActions.quit.trigger()
    }

    // Destructive, so outlined and asked once more: a new identity every peer sees as a key change.
    ActionButton
    {
      objectName: "startWithNewKeysButton"
      visible: database_recovery_screen.keyMissing
      Layout.fillWidth: true
      wide: true
      kind: "danger" // outlined in the danger colour: destructive
      text: qsTr( "Start with new keys" )
      onClicked: new_keys_dialog.open()
    }

    ActionButton
    {
      objectName: "downloadNewerButton"
      visible: database_recovery_screen.newerBuild
      Layout.fillWidth: true
      wide: true
      kind: "filled"
      iconName: "arrow-down"
      text: qsTr( "Download" )
      Accessible.description: appController.downloadPage
      onClicked: Qt.openUrlExternally( appController.downloadPage ) // own: the release page a newer version named, or the site's
    }

    ActionButton
    {
      id: try_again_button
      objectName: "databaseTryAgainButton"
      visible: database_recovery_screen.cannotOpen
      Layout.fillWidth: true
      wide: true
      kind: "filled"
      text: qsTr( "Try again" )
      onClicked: appController.retryDatabaseOpen()
    }
  }

  ConfirmDialog
  {
    id: new_keys_dialog
    anchors.centerIn: parent
    width: Math.min( database_recovery_screen.width * 0.9, 320 )
    heading: qsTr( "Start with new keys" )
    actions: ConfirmAction
    {
      text: qsTr( "Start with new keys" )
      destructive: true
      onTriggered: appController.startWithNewKeys()
    }
    modal: true

    PlainLabel
    {
      width: new_keys_dialog.availableWidth
      //: %1 is BeeBEEP.
      text: qsTr( "%1 closes now: start it again." ).arg( Qt.application.name )
      wrapMode: Text.WordWrap
    }
  }

  // The set-aside is done: the window closes, the next start makes new keys.
  Connections
  {
    target: appController
    function onNewKeysSetAside( done ) { appActions.quit.trigger() }
  }

  ConfirmDialog
  {
    id: start_fresh_dialog
    anchors.centerIn: parent
    width: Math.min( database_recovery_screen.width * 0.9, 320 )
    heading: qsTr( "Start fresh?" )
    actions: ConfirmAction
    {
      text: qsTr( "Start fresh" )
      accessibleName: qsTr( "Start fresh with an empty database" )
      destructive: true
      onTriggered: appController.startFreshDatabase()
    }
    modal: true

    PlainLabel
    {
      // availableWidth, not parent.width -- avoids QQC2 Dialog's own
      // known implicitHeight binding loop, see MessageBubble.qml's own
      // delete_message_dialog comment.
      width: start_fresh_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "Your old data stays on disk (renamed aside, never deleted), but %1 won't be able to show it to you anymore. A new, empty database starts immediately." ).arg( Qt.application.name )
    }
  }

  RestoreBackupFlow { id: recovery_restore_flow; objectName: "recoveryRestoreBackupFlow" }
}
