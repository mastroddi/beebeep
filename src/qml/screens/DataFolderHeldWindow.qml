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

// A start refused because another computer holds the data folder (a copy on
// a stick or a share): the window of its own main() shows before anything
// of the folder is written. Quit is the default; "Open anyway" is
// destructive -- right only when BeeBEEP is no longer open there. One page:
// the buttons at its foot when there is room, scrolled to with the rest when
// a long translation or a small window needs it.
ThemedWindow
{
  id: held_window

  width: 390
  height: 600
  minimumWidth: 320
  minimumHeight: 420
  visible: true
  title: Qt.application.name
  color: theme.backgroundColor

  Flickable
  {
    id: held_flickable
    anchors.fill: parent
    contentWidth: width
    contentHeight: Math.max( held_column.implicitHeight + 48, height )
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: PageScrollBar { flickable: held_flickable }

    ColumnLayout
    {
      id: held_column
      x: 24
      y: 24
      width: held_flickable.width - 48
      height: held_flickable.contentHeight - 48
      spacing: 16

      Item { Layout.fillHeight: true }

      Rectangle
      {
        Layout.alignment: Qt.AlignHCenter
        width: 72
        height: 72
        radius: 36
        color: theme.warningBannerColor
        Accessible.ignored: true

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
        Layout.fillWidth: true
        textFormat: Text.PlainText
        Accessible.role: Accessible.Heading
        Accessible.name: text
        //: The title of the window shown when the data folder is in use by BeeBEEP on another computer (a copy on a USB stick or a network share). %1 is that computer's name.
        text: qsTr( "BeeBEEP is open on %1" ).arg( dataFolderHeldPrompt.host )
        font.bold: true
        font.pointSize: theme.fontSizeTitle
        color: theme.textPrimaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
      }

      PlainLabel
      {
        Layout.fillWidth: true
        //: Under the title "BeeBEEP is open on %1"; the data folder's path follows on its own line.
        text: qsTr( "It is using the same data (messages, contacts and settings) in this folder:" )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
      }

      // The folder on one line, elided in the middle; the whole path selectable and spoken, and copied by the button
      // beside it (Tab: the field, then the button).
      RowLayout
      {
        Layout.fillWidth: true
        spacing: 8

        // enter: read-only, a path to select and copy
        TextField
        {
          id: folder_field
          objectName: "dataFolderHeldPath"
          Layout.fillWidth: true
          readOnly: true
          selectByMouse: true
          horizontalAlignment: activeFocus ? TextInput.AlignLeft : TextInput.AlignHCenter
          text: activeFocus ? dataFolderHeldPrompt.folder : folder_metrics.elidedText
          color: theme.textPrimaryColor
          font.family: themeController.fixedFontFamily
          Accessible.name: qsTr( "Data folder" )
          Accessible.description: dataFolderHeldPrompt.folder

          TextMetrics
          {
            id: folder_metrics
            font: folder_field.font
            text: dataFolderHeldPrompt.folder
            elide: Text.ElideMiddle
            elideWidth: Math.max( 0, folder_field.width - folder_field.leftPadding - folder_field.rightPadding )
          }
        }

        IconButton
        {
          objectName: "dataFolderHeldCopyButton"
          Layout.alignment: Qt.AlignVCenter
          subtle: true
          name: "copy"
          // The recovery screen's own words, so no new string to translate.
          text: qsTranslate( "DatabaseRecoveryScreen", "Copy" ) // the accessible name and the tooltip
          Accessible.description: dataFolderHeldPrompt.folder
          onClicked:
          {
            clipboardController.setText( dataFolderHeldPrompt.folder )
            confirm( qsTranslate( "DatabaseRecoveryScreen", "Copied" ) )
          }
        }
      }

      PlainLabel
      {
        Layout.fillWidth: true
        //: After the data folder's path. %1 is BeeBEEP.
        text: qsTr( "Close %1 there, then open it here." ).arg( Qt.application.name )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
      }

      Item { Layout.fillHeight: true; Layout.minimumHeight: 8 }

      // Visual order is Tab order: Quit first, the default and focused.
      ActionButton
      {
        id: quit_button
        objectName: "dataFolderHeldQuitButton"
        Layout.fillWidth: true
        wide: true
        kind: "filled"
        focus: true
        //: Ends this start and changes nothing: the window shown when the data folder is in use on another computer.
        text: qsTr( "Quit" )
        onClicked: dataFolderHeldPrompt.quit()
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
      }

      // Destructive, so outlined in the danger colour and never the default.
      ActionButton
      {
        objectName: "dataFolderHeldOpenAnywayButton"
        Layout.fillWidth: true
        Layout.topMargin: 6
        wide: true
        kind: "danger"
        //: Takes the data folder over from the other computer: right only when BeeBEEP is no longer open there.
        text: qsTr( "Open anyway" )
        Accessible.description: open_anyway_hint.text
        onClicked: dataFolderHeldPrompt.openAnyway()
      }

      PlainLabel
      {
        id: open_anyway_hint
        Layout.fillWidth: true
        Accessible.ignored: true // said with the button
        //: Under the "Open anyway" button: use exactly that button's translation. %1 is the other computer's name.
        text: qsTr( "Note: use \"Open anyway\" only if BeeBEEP is no longer open on %1, for example if that computer was switched off suddenly or the USB stick was removed while BeeBEEP was open." ).arg( dataFolderHeldPrompt.host )
        font.pointSize: theme.fontSizeSmall
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
      }
    }
  }

  Shortcut
  {
    sequences: [ StandardKey.Cancel ]
    onActivated: dataFolderHeldPrompt.quit()
  }
}
