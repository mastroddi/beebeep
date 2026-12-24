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

// Code to send, pushed from the composer's "+" (ComposerActionsMenu.qml)
// over the conversation, desktop only: the language, optional, then a
// plain field in the platform's fixed font where the code is pasted as it
// is -- no formatting, no wrapping, Tab a tab -- with how many lines and
// characters it has, and Send. The sender's edit of a code message opens
// it too, filled, and Send then replaces the text.
//
// **Long code goes as a file** (CodeViewer::codeAsFileThreshold,
// a parameter): from there "Send as a file" is offered beside Send, and
// past a message's own limit it is the only way. **A paste is never cut**:
// the field takes all of it, and what is too long for a message says so
// and leaves the file -- a code cut without a word would be sent as if it
// were the whole.
//
// **Tab is a tab here**: code is indented with it. Ctrl+Tab and
// Ctrl+Shift+Tab move on to the next control and back, as in every editor
// where Tab is taken; Ctrl+Return sends. Back leaves without sending.
Item
{
  id: code_screen
  objectName: "codeComposeScreen"

  /** The chat it is sent to: the conversation's model must still be on it when Send is pressed. */
  property var chatId: 0
  /** The code message being edited; empty for a new one. */
  property string editingMessageUuid: ""
  readonly property bool isEdit: code_screen.editingMessageUuid.length > 0
  /** What the fields hold -- set when editing, and by the console's gui_show for the screenshots. */
  property alias typedCode: code_area.text
  property alias typedLanguage: language_row.text
  readonly property int length: code_area.length
  // The newline that ends the code opens no line, as in the block.
  readonly property int lineCount: code_area.text.length === 0 ? 0 : ( code_area.text.endsWith( "\n" ) ? code_area.text.slice( 0, -1 ) : code_area.text ).split( "\n" ).length
  readonly property bool isOverLimit: code_screen.length > appController.maxChatTextLength
  readonly property bool isLong: code_screen.length >= codeViewer.codeAsFileThreshold
  readonly property bool hasCode: ( code_area.text + code_area.preeditText ).trim().length > 0
  readonly property bool canSend: code_screen.hasCode && !code_screen.isOverLimit
  readonly property bool canSendAsFile: code_screen.hasCode && !code_screen.isEdit && code_screen.isLong
  /** Why the last Send was refused, as ChatMessageListModel words it; empty otherwise. */
  property string refusal: ""

  function send()
  {
    if( !code_screen.canSend || chatMessageListModel.chatId !== code_screen.chatId || chatMessageListModel.sendPending )
      return
    if( code_screen.isEdit )
      chatMessageListModel.editCode( code_screen.editingMessageUuid, code_area.text )
    else
      chatMessageListModel.sendCode( code_area.text, language_row.text )
  }

  // The model's answer: a refusal keeps the screen open and says why.
  Connections
  {
    target: chatMessageListModel
    function onSendFinished( what, refusal )
    {
      if( what !== ( code_screen.isEdit ? "edit" : "code" ) || chatMessageListModel.chatId !== code_screen.chatId )
        return
      code_screen.refusal = refusal
      if( refusal.length !== 0 )
        return
      if( !code_screen.isEdit )
        codeViewer.noteLanguageUsed( language_row.text )
      code_screen.StackView.view.back()
    }
  }

  function sendAsFile()
  {
    if( !code_screen.canSendAsFile )
      return
    if( !fileTransferController.sendCodeAsFile( code_screen.chatId, code_area.text, language_row.text ) )
      code_screen.refusal = "fileTooLong" // past the bound of a file made here, the code kept
  }

  // Core's answer to sendAsFile(): back to the chat once offered.
  Connections
  {
    target: fileTransferController
    function onSentAsFile( chatId, kind, offered )
    {
      if( kind !== "code" || chatId !== code_screen.chatId )
        return
      if( !offered )
      {
        code_screen.refusal = "fileFailed"
        return
      }
      codeViewer.noteLanguageUsed( language_row.text )
      code_screen.StackView.view.back()
    }
  }

  function refusalText( word )
  {
    switch( word )
    {
    case "": return ""
    case "textOnly": return qsTr( "Code cannot be sent in this chat." )
    case "fileFailed": return qsTr( "The code could not be sent as a file." )
    case "fileTooLong": return qsTr( "Too long to send as a file." )
    default: return qsTr( "The code could not be sent." )
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: code_screen.isEdit ? qsTr( "Edit code" ) : qsTr( "Send code" )
      onBackRequested: code_screen.StackView.view.back()
    }

    ColumnLayout
    {
      id: content_column
      // At most its stack's readable width, centred, as every form; the code takes the height left.
      Layout.preferredWidth: Math.min( code_screen.width - 32, code_screen.StackView.view?.readableWidth ?? code_screen.width )
      Layout.maximumWidth: Layout.preferredWidth
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      Layout.topMargin: 16
      Layout.bottomMargin: 16
      spacing: 12

      SettingsSection
      {
        Layout.fillWidth: true

        // The common languages and BeeBEEP's own (codeViewer.knownLanguages, the same list
        // that names a file's extension), the last ones sent in first, or any other name typed in.
        SuggestFieldRow
        {
          id: language_row
          objectName: "codeLanguageRow"
          label: qsTr( "Language (optional)" )
          placeholderText: qsTr( "For example Python, C++, bash" )
          pinned: codeViewer.recentLanguages
          choices: codeViewer.knownLanguages
          maximumLength: codeViewer.languageMaxLength
          enabled: !code_screen.isEdit // an edit changes the text only: the language stays as sent
          onAccepted: code_area.forceActiveFocus()
        }
      }

      Rectangle
      {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 160
        radius: theme.cardRadius
        color: theme.inputFieldColor
        border.width: code_area.activeFocus ? 2 : 1
        border.color: code_area.activeFocus ? theme.accentColor : theme.inputBorderColor

        ScrollView
        {
          id: code_scroll
          anchors.fill: parent
          anchors.margins: 4
          clip: true

          // tab: code is indented with it; Ctrl+Tab and Ctrl+Shift+Tab move on and back
          TextArea
          {
            id: code_area
            objectName: "codeTextArea"
            inputMethodHints: Qt.ImhNoFullscreen
            wrapMode: TextArea.NoWrap
            verticalAlignment: TextArea.AlignTop // FluentWinUI3 centres a text area's text
            textFormat: TextEdit.PlainText
            font.family: themeController.fixedFontFamily
            tabStopDistance: code_metrics.averageCharacterWidth * 4
            color: theme.textPrimaryColor
            placeholderText: qsTr( "Paste the code here" )
            placeholderTextColor: "transparent" // FieldHint shows it
            background: null
            Accessible.name: qsTr( "Code" )
            Accessible.description: limit_label.text
            Component.onCompleted: code_area.forceActiveFocus()
            Keys.onPressed: ( event ) =>
            {
              if( ( event.modifiers & Qt.ControlModifier ) && ( event.key === Qt.Key_Return || event.key === Qt.Key_Enter ) )
              {
                code_screen.send()
                event.accepted = true
              }
              else if( ( event.modifiers & Qt.ControlModifier ) && event.key === Qt.Key_Tab )
              {
                code_area.nextItemInFocusChain( true ).forceActiveFocus( Qt.TabFocusReason )
                event.accepted = true
              }
              else if( ( event.modifiers & Qt.ControlModifier ) && event.key === Qt.Key_Backtab )
              {
                code_area.nextItemInFocusChain( false ).forceActiveFocus( Qt.BacktabFocusReason )
                event.accepted = true
              }
            }
            onTextChanged: code_screen.refusal = ""

            FieldHint
            {
              field: code_area
            }

            FontMetrics
            {
              id: code_metrics
              font: code_area.font
            }
          }
        }
      }

      PlainLabel
      {
        id: limit_label
        objectName: "codeLimitLabel"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        wrapMode: Text.WordWrap
        font.pointSize: theme.fontSizeCaption
        color: code_screen.isOverLimit ? theme.dangerColor : theme.textSecondaryColor
        text: code_screen.isOverLimit
              ? qsTr( "Too long for a message: %1 of %2 characters. Send it as a file." ).arg( code_screen.length ).arg( appController.maxChatTextLength )
              : code_screen.isLong && !code_screen.isEdit
                ? qsTr( "%n line(s), %1 characters: long code is easier to read as a file.", "", code_screen.lineCount ).arg( code_screen.length )
                : qsTr( "%n line(s), %1 characters", "", code_screen.lineCount ).arg( code_screen.length )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }

      PlainLabel
      {
        objectName: "codeProblemLabel"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: text.length > 0
        wrapMode: Text.WordWrap
        color: theme.dangerColor
        text: code_screen.refusalText( code_screen.refusal )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 12

        ActionButton
        {
          objectName: "codeSendAsFileButton"
          visible: code_screen.canSendAsFile
          Layout.fillWidth: true
          text: qsTr( "Send as a file" )
          iconName: "file"
          onClicked: code_screen.sendAsFile()
        }

        ActionButton
        {
          objectName: "codeSendButton"
          Layout.fillWidth: true
          kind: "filled"
          text: code_screen.isEdit ? qsTr( "Save" ) : qsTr( "Send" )
          iconName: code_screen.isEdit ? "check" : "send"
          enabled: code_screen.canSend
          onClicked: code_screen.send()
        }
      }
    }
  }
}
