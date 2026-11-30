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

// The console in Settings: the Automation section itself (SettingsScreen.qml)
// on the desktop: a program of the person's on this computer may control
// BeeBEEP through the local console, for this run only. What it may do is
// chosen first ("Look only", the default, or "Act as you"), only while off;
// switching on shows a new address and a new password, each with its Copy;
// switching off cuts every program at once. A console started from the
// command line is shown instead, read-only, and the switch is absent:
// whoever started it decides its end. Nothing here is saved but the
// folder for files, a path the person can always make BeeBEEP forget.
Item
{
  id: console_screen
  objectName: "consoleSettingsScreen" // Shell.showConsoleSettings() finds it on top

  Component.onCompleted: consoleController.refreshFolder() // it may have gone since it was chosen

  // A row of the card: its label, and under it what the row holds -- the
  // address with its copy icon, the password as a ValueField.
  component LabeledRow: Item
  {
    id: labeled_row

    property string title
    /** Managed by SettingsSection -- off on the card's last visible row. */
    property bool showDivider: true
    property bool dividerHooked: false
    default property alias content: content_column.data

    Layout.fillWidth: true
    implicitHeight: content_column.implicitHeight + 16

    ColumnLayout
    {
      id: content_column
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.leftMargin: 14
      anchors.rightMargin: 6
      anchors.topMargin: 8
      spacing: 0

      PlainLabel
      {
        Layout.fillWidth: true
        text: labeled_row.title
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap // a longer language takes a second line, never past the row
        color: theme.textPrimaryColor
      }
    }

    Rectangle
    {
      visible: labeled_row.showDivider
      height: 1
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      anchors.leftMargin: 14
      color: theme.dividerColor
    }
  }

  /** Said on the icon that was pressed once its value is copied: the page never moves. */
  readonly property string copiedText: qsTr( "Copied" )

  Connections
  {
    target: consoleController
    function onStateChanged() { if( !consoleController.on ) password_field.shown = false }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      hidesBackBesideList: true // the Automation section itself
      title: qsTr( "Console" )
      onBackRequested: console_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, console_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: qsTr( "Let a program on this computer control BeeBEEP." )
        }

        // A console started from the command line: what it is, in words --
        // hidden with the banner only for a Debug build's screenshots.
        NoticeBar
        {
          id: command_line_notice
          objectName: "commandLineNotice"
          visible: consoleController.startedFromCommandLine && !consoleGuiController.consoleBannerHidden
          card: true
          warning: consoleController.commandLineDebug
          text: consoleController.commandLineFiles.length > 0
                ? consoleController.commandLineDescription + "\n" + consoleController.commandLineFiles
                : consoleController.commandLineDescription
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: !consoleController.startedFromCommandLine

          SettingsRow
          {
            iconName: "monitor"
            title: qsTr( "Console" )
            value: consoleController.on
              ? qsTr( "On" )
              //: The state of the console: the subject is the console.
              : qsTr( "Off" )
            trailing: ToggleSwitch
            {
              id: console_switch
              objectName: "consoleSwitch"
              Accessible.name: qsTr( "Console" ) // the row's title: the switch has no text of its own
              checked: consoleController.on
              onToggled:
              {
                if( checked )
                  consoleController.switchOn()
                else
                  consoleController.switchOff()
                checked = Qt.binding( function() { return consoleController.on } )
              }
            }
          }
        }

        PlainLabel
        {
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: consoleController.lastError.length > 0
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          text: qsTr( "The console could not start: %1" ).arg( consoleController.lastError )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: consoleController.on

          LabeledRow
          {
            objectName: "addressRow"
            title: qsTr( "Address" )

            RowLayout
            {
              Layout.fillWidth: true
              spacing: 0

              // Not a secret: shown whole, folding anywhere; its Copy carries it.
              PlainLabel
              {
                objectName: "addressValue"
                Layout.fillWidth: true
                text: consoleController.address
                horizontalAlignment: Text.AlignLeft
                color: theme.textSecondaryColor
                font.pointSize: theme.fontSizeCaption
                wrapMode: Text.WrapAnywhere
              }

              IconButton
              {
                objectName: "copyAddressButton"
                subtle: true
                name: "copy"
                text: qsTr( "Copy" ) // the accessible name and the tooltip: the picture's word
                Accessible.description: qsTr( "Address" ) // which value: the password has its own Copy
                onClicked:
                {
                  clipboardController.setText( consoleController.address )
                  confirm( console_screen.copiedText )
                }
              }
            }
          }

          LabeledRow
          {
            objectName: "passwordRow"
            visible: !consoleController.startedFromCommandLine
            title: qsTr( "Password" )

            // enter: nothing: read-only, a value to copy
            ValueField
            {
              id: password_field
              objectName: "passwordField"
              readOnly: true
              concealable: true
              copyable: true
              accessibleName: qsTr( "Password" )
              text: consoleController.password
              onCopyRequested:
              {
                clipboardController.setText( consoleController.password )
                confirmCopy( console_screen.copiedText )
              }
            }
          }

          SettingsRow
          {
            objectName: "connectedRow"
            title: qsTr( "%n program(s) connected", "", consoleController.connectedCount )
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: !consoleController.startedFromCommandLine
          title: qsTr( "What a program may do" )
          // A new scope is a new password and a new console: chosen only while off.
          enabled: !consoleController.on
          opacity: enabled ? 1.0 : 0.5

          ChoiceRow
          {
            objectName: "lookOnlyChoice"
            title: qsTr( "Look only" )
            description: qsTr( "It can read your chats and your contacts, and change nothing." )
            checked: consoleController.scope === "read"
            onClicked: consoleController.scope = "read"
          }

          ChoiceRow
          {
            objectName: "actAsYouChoice"
            title: qsTr( "Act as you" )
            description: qsTr( "It can also write and do what you do in BeeBEEP, but it cannot quit it, take it offline or change its security." )
            checked: consoleController.scope === "user"
            onClicked: consoleController.scope = "user"
          }
        }

        // The one folder a program may name files in. Chosen only while
        // off, as the power is; --console-file-root's is shown, with no way
        // to change it. Absent with a console from the command line: its
        // notice already says where its files may be.
        SettingsSection
        {
          objectName: "consoleFolderSection"
          Layout.fillWidth: true
          visible: !consoleController.startedFromCommandLine
          enabled: !consoleController.on
          opacity: enabled ? 1.0 : 0.5

          SettingsRow
          {
            objectName: "consoleFolderRow"
            iconName: "folder"
            //: The Console page: the one folder a connected program may use files from.
            title: qsTr( "Folder for files" )
            subtitle: consoleController.folder.length > 0 ? consoleController.folder
                                                          //: The Console page, under "Folder for files", when none is in force.
                                                          : qsTr( "No folder: a program cannot name files on this computer." )
            navigates: !consoleController.folderLocked
            onClicked: console_folder_dialog.open()
          }

          SettingsRow
          {
            objectName: "forgetConsoleFolderRow"
            visible: consoleController.folderStored && !consoleController.folderLocked
            //: The Console page: forgets the chosen folder and deletes nothing, so it does not say "Remove".
            title: qsTr( "Stop using this folder" )
            navigates: true
            onClicked: consoleController.forgetFolder()
          }
        }

        // A notice, with its icon: it says what happened to a folder the
        // row may no longer show, and a whole sentence with a path reads better on a card.
        NoticeBar
        {
          objectName: "consoleFolderRefusal"
          visible: text.length > 0 && !consoleController.startedFromCommandLine
          card: true
          warning: true
          text: consoleController.folderRefusal
        }

        Label
        {
          objectName: "consoleFolderCaption"
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          Layout.topMargin: -6
          visible: !consoleController.startedFromCommandLine
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          //: The Console page, before the folder's caption, when --console-file-root decides the folder. Feminine: the folder.
          text: ( consoleController.folderLocked ? qsTr( "Set on the command line." ) + " " : "" )
                //: The Console page, under "Folder for files". "Act as you" is the name of the choice just above it.
                //: Names the setting 'Act as you': use exactly that setting's translation.
                + qsTr( "With \"Act as you\", a program may use the files in this folder, and no others." )
        }

        // Chosen only while off: with the switch on top, say what to do.
        Label
        {
          objectName: "scopeHint"
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: consoleController.on && !consoleController.startedFromCommandLine
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: qsTr( "Switch the console off to change this." )
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: !consoleController.startedFromCommandLine
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: qsTr( "Off at every start. Each time it is switched on, the address and the password are new." )
        }
      }
    }
  }

  FolderDialog
  {
    id: console_folder_dialog
    //: The title of the folder picker of the Console page's "Folder for files".
    title: qsTr( "Choose the folder for files" )
    currentFolder: consoleController.folderUrl
    onAccepted: consoleController.chooseFolder( selectedFolder )
  }
}
