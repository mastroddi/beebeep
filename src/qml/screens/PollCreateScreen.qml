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

// A new poll, pushed from the composer's "+" (ComposerActionsMenu.qml)
// over the conversation on a phone, in the chat's column on a computer: the
// question, the answers, "Allow multiple answers", the one line saying who
// sees what, Send. **A new empty answer appears when the last one is
// typed in** (WhatsApp), up to the most a poll has; every answer but the
// one still empty can be removed while more than the fewest are left.
// Enter moves to the next field. The limits are the fields' own lengths,
// so a question or an answer too long cannot be typed; Send waits for a
// question and two answers that differ. Back leaves without sending.
Item
{
  id: poll_screen
  objectName: "pollCreateScreen"

  /** The chat it is sent to: the conversation's model must still be on it when Send is pressed. */
  property var chatId: 0
  /** The most answers and the limits, as SmartPollRules has them (appController). */
  readonly property int maxAnswers: appController.pollMaxAnswers
  readonly property int minAnswers: appController.pollMinAnswers
  /** What the question field holds -- the console's gui_show types it for the screenshots. */
  property alias typedQuestion: question_row.text
  /** The answers typed, set by the console's gui_show for the screenshots: setAnswers() with them. */
  property var typedAnswers: []
  onTypedAnswersChanged: poll_screen.setAnswers( poll_screen.typedAnswers )
  /** The answers typed, the empty ones left out. */
  readonly property var filledAnswers:
  {
    const filled = []
    for( let i = 0; i < answers_model.count; ++i )
    {
      const text = answers_model.get( i ).text.trim()
      if( text.length > 0 )
        filled.push( text )
    }
    return filled
  }
  /** Two answers that read the same, ignoring case: Send waits, the reason said. */
  readonly property bool hasSameAnswers:
  {
    const seen = {}
    for( const answer of poll_screen.filledAnswers )
    {
      const key = answer.toLocaleLowerCase()
      if( seen[ key ] )
        return true
      seen[ key ] = true
    }
    return false
  }
  readonly property bool canSend: question_row.composedText.trim().length > 0 && poll_screen.filledAnswers.length >= poll_screen.minAnswers && !poll_screen.hasSameAnswers
  /** Why the last Send was refused, as SmartPollRules words it; empty otherwise. */
  property string refusal: ""

  /** Sets the answers, as the screenshots' scene does: the growing list keeps its empty last field. */
  function setAnswers( texts )
  {
    answers_model.clear()
    for( const text of texts )
      answers_model.append( { text: text } )
    poll_screen.growIfNeeded()
  }

  /** Never fewer fields than a poll's fewest answers, and one empty field at the end while there is room for one. */
  function growIfNeeded()
  {
    while( answers_model.count < poll_screen.minAnswers )
      answers_model.append( { text: "" } )
    if( answers_model.count < poll_screen.maxAnswers && answers_model.get( answers_model.count - 1 ).text.length > 0 )
      answers_model.append( { text: "" } )
  }

  function send()
  {
    if( !poll_screen.canSend || chatMessageListModel.chatId !== poll_screen.chatId || chatMessageListModel.sendPending )
      return
    chatMessageListModel.sendPoll( question_row.text, poll_screen.filledAnswers, multiple_switch.checked )
  }

  // The model's answer: a refusal keeps the screen open and says why.
  Connections
  {
    target: chatMessageListModel
    function onSendFinished( what, refusal )
    {
      if( what !== "poll" || chatMessageListModel.chatId !== poll_screen.chatId )
        return
      poll_screen.refusal = refusal
      if( refusal.length === 0 )
        poll_screen.StackView.view.back()
    }
  }

  function refusalText( word )
  {
    switch( word )
    {
    case "notHere": return qsTr( "A poll cannot be sent in this chat." )
    case "tooLong": return qsTr( "The question or an answer is too long." )
    case "tooFew": return qsTr( "Write at least two answers." )
    case "tooMany": return qsTr( "A poll has at most %1 answers." ).arg( poll_screen.maxAnswers )
    case "sameAnswers": return qsTr( "Two answers are the same." )
    case "emptyQuestion": return qsTr( "Write the question." )
    default: return word.length > 0 ? qsTr( "The poll could not be sent." ) : ""
    }
  }

  ListModel
  {
    id: answers_model
    ListElement { text: "" }
    ListElement { text: "" }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "New poll" )
      onBackRequested: poll_screen.StackView.view.back()
    }

    Flickable
    {
      id: poll_flickable
      objectName: "pollFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: poll_flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, poll_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 18

        SettingsSection
        {
          Layout.fillWidth: true

          // enter: moves on to the first answer (the Connections below)
          FieldRow
          {
            id: question_row
            objectName: "pollQuestionRow"
            label: qsTr( "Question" )
            maximumLength: appController.pollMaxQuestionLength
            Component.onCompleted: question_row.field.forceActiveFocus()
            Connections
            {
              target: question_row.field
              function onAccepted() { answers_repeater.itemAt( 0 )?.focusField() }
            }
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          text: qsTr( "Answers" )
          wrapMode: Text.Wrap
          font.pointSize: theme.fontSizeCaption
          font.bold: true
          color: theme.textSecondaryColor
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            id: answers_repeater
            model: answers_model

            delegate: Item
            {
              id: answer_row
              required property int index
              required property string text
              readonly property bool isLastEmpty: answer_row.index === answers_model.count - 1 && answer_row.text.length === 0
              readonly property bool removable: !answer_row.isLastEmpty && answers_model.count > poll_screen.minAnswers
              property bool showDivider: true
              property bool dividerHooked: false

              function focusField() { answer_field.forceActiveFocus() }

              Layout.fillWidth: true
              implicitHeight: answer_layout.implicitHeight + 16

              RowLayout
              {
                id: answer_layout
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 14
                anchors.rightMargin: 6
                spacing: 6

                TextField
                {
                  id: answer_field
                  objectName: "pollAnswerField" + answer_row.index
                  inputMethodHints: Qt.ImhNoFullscreen
                  Layout.fillWidth: true
                  text: answer_row.text
                  maximumLength: appController.pollMaxAnswerLength
                  placeholderText: answer_row.isLastEmpty && answer_row.index >= poll_screen.minAnswers ? qsTr( "Add an answer" ) : qsTr( "Answer %1" ).arg( answer_row.index + 1 )
                  color: theme.textPrimaryColor
                  Accessible.name: qsTr( "Answer %1" ).arg( answer_row.index + 1 )
                  onTextEdited:
                  {
                    answers_model.setProperty( answer_row.index, "text", answer_field.text )
                    poll_screen.growIfNeeded()
                  }
                  onAccepted:
                  {
                    const next = answers_repeater.itemAt( answer_row.index + 1 )
                    if( next )
                      next.focusField()
                  }
                }

                IconButton
                {
                  objectName: "pollAnswerRemove" + answer_row.index
                  visible: answer_row.removable
                  name: "close"
                  color: theme.textSecondaryColor
                  text: qsTr( "Remove answer %1" ).arg( answer_row.index + 1 )
                  onClicked:
                  {
                    // Taken before the row goes: its delegate, and this button's context with it, is destroyed by the remove.
                    const screen = poll_screen
                    answers_model.remove( answer_row.index )
                    screen.growIfNeeded()
                  }
                }
              }
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            objectName: "pollMultipleRow"
            iconName: "check-double"
            title: qsTr( "Allow multiple answers" )
            trailing: ToggleSwitch
            {
              id: multiple_switch
              objectName: "pollMultipleSwitch"
              Accessible.name: qsTr( "Allow multiple answers" ) // the row's title: the switch has no text of its own
              checked: true
            }
          }
        }

        Label
        {
          objectName: "pollVisibilityLabel"
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: qsTr( "Everyone in the chat sees who voted for what." )
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }

        PlainLabel
        {
          objectName: "pollProblemLabel"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: text.length > 0
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          text: poll_screen.hasSameAnswers ? poll_screen.refusalText( "sameAnswers" ) : poll_screen.refusalText( poll_screen.refusal )
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }
      }
    }

    // The page's way on, pinned under the answers: a long poll never scrolls Send away.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: content_column.width

      ActionButton
      {
        objectName: "pollSendButton"
        wide: true
        kind: "filled"
        Layout.fillWidth: true
        text: qsTr( "Send" )
        iconName: "send"
        enabled: poll_screen.canSend
        onClicked: poll_screen.send()
      }
    }
  }
}
