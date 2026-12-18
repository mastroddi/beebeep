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
import "../components/KeepMessagesText.js" as KeepMessagesText

// How long the messages stay on this device: the general rule, pushed from
// SettingsDataScreen.qml, or with chatId a chat's own, pushed from its
// information and from the notice inside it, with "As in Settings" first.
// A rule that keeps them longer applies on tap; one that deletes some asks
// first, with their number (KeepMessagesController). While they are
// counted the choice tapped shows it and no other can be taken. Several of
// these pages can be alive, one in each tab: each takes its own answers
// alone, and forgets its choice once it is no longer shown.
Item
{
  id: keep_messages_screen
  objectName: "keepMessagesScreen"

  /** The chat the choice is for; 0 for the general rule. */
  property var chatId: 0
  readonly property bool isForChat: chatId !== 0
  /** The rule in force here, and the choice that gives it. */
  readonly property string rule: { keepMessagesController.rule; own_choice; return keepMessagesController.ruleOf( keep_messages_screen.chatId ) }
  readonly property string choice: isForChat ? own_choice : keepMessagesController.rule
  property string own_choice: keepMessagesController.choiceOf( chatId )

  /** A rule whose question is shown, questionCount its number, made up: Delete there sets nothing -- the console's gui_show, for the screenshots. */
  property string questionAsked
  property int questionCount: 0
  onQuestionAskedChanged: if( questionAsked.length > 0 ) question_asked_timer.start()

  // Set as the page is pushed, before it has its width: opened once it has slid in.
  Timer
  {
    id: question_asked_timer
    interval: 300
    onTriggered: delete_older_dialog.ask( keep_messages_screen.questionAsked, keep_messages_screen.questionCount )
  }

  // On top of its stack in the tab shown. Left -- closed, or another tab in front, a notification tapped --, the choice
  // being counted or asked about is forgotten: a question over another page would be answered for that one.
  readonly property bool onScreen: StackView.status === StackView.Active && StackView.view !== null && StackView.view.shown
  onOnScreenChanged: if( !onScreen ) forget()
  Component.onDestruction: keepMessagesController.cancel( keep_messages_screen )

  function forget()
  {
    keepMessagesController.cancel( keep_messages_screen )
    delete_older_dialog.close()
  }

  Connections
  {
    target: keepMessagesController
    function onRulesChanged() { keep_messages_screen.own_choice = keepMessagesController.choiceOf( keep_messages_screen.chatId ) }
    function onConfirmationNeeded( asker, ruleWord, count )
    {
      if( asker !== keep_messages_screen )
        return
      count_failed_note.failed = false
      delete_older_dialog.ask( ruleWord, count )
    }
    function onCountFailed( asker )
    {
      if( asker === keep_messages_screen )
        count_failed_note.failed = true
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Auto-delete messages" )
      onBackRequested: keep_messages_screen.StackView.view.back()
    }

    Flickable
    {
      id: keep_messages_flickable
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: keep_messages_flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, keep_messages_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        PlainLabel
        {
          objectName: "keepMessagesQuestion"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          font.bold: true
          color: theme.textPrimaryColor
          text: qsTr( "Delete messages automatically?" )
          Accessible.role: Accessible.Heading
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: keep_messages_screen.isForChat ? [ "AsInSettings" ].concat( keepMessagesController.choices ) : keepMessagesController.choices

            ChoiceRow
            {
              required property string modelData
              objectName: "keepMessages" + modelData
              title: modelData === "AsInSettings" ? KeepMessagesText.asInSettings( keepMessagesController.rule ) : KeepMessagesText.choiceName( modelData )
              isDefault: !keep_messages_screen.isForChat && modelData === "Forever" // a chat's default names the settings' own
              checked: keep_messages_screen.choice === modelData
              lockedByAdministrator: keepMessagesController.locked
              busy: keepMessagesController.countingAsker === keep_messages_screen && keepMessagesController.countingWord === modelData
              onClicked:
              {
                count_failed_note.failed = false
                keepMessagesController.choose( keep_messages_screen, keep_messages_screen.chatId, modelData )
              }
            }
          }
        }

        PlainLabel
        {
          id: count_failed_note
          objectName: "keepMessagesCountFailed"
          property bool failed: false
          visible: count_failed_note.failed
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          text: qsTr( "Your choice was not saved: BeeBEEP could not count the messages to delete. Try again." )
          onFailedChanged: if( failed ) count_failed_note.Accessible.announce( count_failed_note.text, Accessible.Assertive )
        }

        PlainLabel
        {
          objectName: "keepMessagesUntilCloseNote"
          visible: keep_messages_screen.rule === "UntilClose"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          //: Under the choice "When BeeBEEP closes"; the subject is the messages.
          text: qsTr( "They are deleted when you quit BeeBEEP, or at its next start at the latest." )
        }

        PlainLabel
        {
          objectName: "keepMessagesOnlyHereNote"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "Messages are deleted from this device only: the others keep theirs." )
        }

        PlainLabel
        {
          objectName: "keepMessagesNeverDeletedNote"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "Never deleted: messages you have not read, messages not delivered yet, important and pinned ones." )
        }

        PlainLabel
        {
          objectName: "keepMessagesOwnChoicesNote"
          visible: !keep_messages_screen.isForChat && keepMessagesController.chatsWithOwnRule > 0
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          //: Settings > Data > Auto-delete messages: these chats do not follow the choice made here.
          text: qsTr( "%n chat(s) with a choice of their own", "", keepMessagesController.chatsWithOwnRule )
        }
      }
    }
  }

  ConfirmDialog
  {
    id: delete_older_dialog
    objectName: "deleteOlderMessagesDialog"

    property string rule
    property int count: 0

    function ask( rule, count )
    {
      delete_older_dialog.rule = rule
      delete_older_dialog.count = count
      delete_older_dialog.open()
    }

    anchors.centerIn: parent
    width: Math.min( keep_messages_screen.width * 0.9, 320 )
    heading: qsTr( "Delete messages?" )
    onRejected: keepMessagesController.cancel( keep_messages_screen )
    actions: ConfirmAction
    {
      text: qsTr( "Delete" )
      accessibleName: qsTr( "Delete" )
      destructive: true
      onTriggered: keepMessagesController.confirm( keep_messages_screen )
    }

    PlainLabel
    {
      objectName: "deleteOlderMessagesText"
      width: delete_older_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: KeepMessagesText.willBeDeleted( delete_older_dialog.rule, delete_older_dialog.count )
    }

    PlainLabel
    {
      width: delete_older_dialog.availableWidth
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      //: The last line of the question before messages are deleted.
      text: qsTr( "They cannot be recovered." )
    }
  }
}
