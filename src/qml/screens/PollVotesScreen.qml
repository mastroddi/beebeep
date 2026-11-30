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

// Who chose what on a poll, pushed by its card's "View votes" (PollCard.qml
// through ConversationScreen.qml), as the message's information is: each
// answer with how many chose it, then the people who did -- avatar and
// name, the earliest first -- and who may vote and has not ("Not voted
// yet", the local user first); once closed, the record's "Did not vote",
// every name as it was at the closing. Everyone in the chat sees it: a vote travels
// from the voter's own installation, so no name could be kept from the
// others anyway. Kept fresh while open, as MessageInfoScreen.qml is.
Item
{
  id: votes_screen
  objectName: "pollVotesScreen"

  property var messageUuid: undefined
  property string question
  property var answers: []
  property var notVoted: ({})

  function refresh()
  {
    // The console opens the screen first and sets its poll after: until
    // then there is no poll to read.
    if( !votes_screen.messageUuid )
      return
    votes_screen.answers = chatMessageListModel.pollVotes( votes_screen.messageUuid )
    votes_screen.notVoted = chatMessageListModel.pollNotVoted( votes_screen.messageUuid )
  }

  // One person, as every list of this screen shows them: avatar and name.
  component PollVoterRow: Item
  {
    id: voter_row
    required property var modelData
    property bool showDivider: true
    property bool dividerHooked: false
    Layout.fillWidth: true
    implicitHeight: 52
    Accessible.role: Accessible.StaticText
    Accessible.name: voter_row.modelData.name

    RowLayout
    {
      anchors.fill: parent
      anchors.leftMargin: 14
      anchors.rightMargin: 14
      spacing: 12

      AvatarImage
      {
        Layout.preferredWidth: 32
        Layout.preferredHeight: 32
        userId: voter_row.modelData.userId
        avatarVersion: voter_row.modelData.avatarVersion
        displayName: voter_row.modelData.avatarName
        colorHex: voter_row.modelData.color
        Accessible.ignored: true
      }

      PlainLabel
      {
        Layout.fillWidth: true
        elide: Text.ElideRight
        color: theme.textPrimaryColor
        text: voter_row.modelData.name
        Accessible.ignored: true
      }
    }
  }

  Component.onCompleted: votes_screen.refresh()
  onMessageUuidChanged: votes_screen.refresh()

  Connections
  {
    target: chatMessageListModel
    function onDataChanged() { votes_screen.refresh() }
    function onRowsInserted() { votes_screen.refresh() } // its poll's row may come after the screen: opened by name, or as it arrives
    function onModelReset() { votes_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Poll votes" )
      onBackRequested: votes_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, votes_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        PlainLabel
        {
          objectName: "pollVotesQuestion"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          wrapMode: Text.WordWrap
          font.bold: true
          font.pointSize: theme.fontSizeTitle
          color: theme.textPrimaryColor
          text: votes_screen.question
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }

        Repeater
        {
          model: votes_screen.answers

          delegate: ColumnLayout
          {
            id: answer_section
            required property var modelData
            Layout.fillWidth: true
            spacing: 6

            RowLayout
            {
              Layout.fillWidth: true
              Layout.leftMargin: 4
              Layout.rightMargin: 4

              PlainLabel
              {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.bold: true
                color: theme.textPrimaryColor
                text: answer_section.modelData.text
                Accessible.role: Accessible.Heading
                Accessible.name: qsTr( "%1, %n vote(s)", "", answer_section.modelData.count ).arg( answer_section.modelData.text )
              }

              PlainLabel
              {
                color: theme.textSecondaryColor
                font.pointSize: theme.fontSizeCaption
                text: qsTr( "%n vote(s)", "", answer_section.modelData.count ) // fits: a count beside the answer, which wraps
                Accessible.ignored: true
              }
            }

            SettingsSection
            {
              Layout.fillWidth: true
              visible: answer_section.modelData.voters.length > 0

              Repeater
              {
                model: answer_section.modelData.voters
                delegate: PollVoterRow {}
              }
            }

            Label
            {
              textFormat: Text.PlainText
              Layout.fillWidth: true
              Layout.leftMargin: 4
              visible: answer_section.modelData.voters.length === 0
              color: theme.textSecondaryColor
              font.pointSize: theme.fontSizeCaption
              font.italic: themeController.drawsItalic( text, themeController.fontRevision )
              text: qsTr( "Nobody chose this answer" )
              wrapMode: Text.Wrap
            }
          }
        }

        // Who may vote and has not; once closed, who did not -- unless it was closed before its record.
        ColumnLayout
        {
          id: not_voted_section
          readonly property var voters: votes_screen.notVoted.voters || []
          readonly property bool closed: votes_screen.notVoted.closed === true
          Layout.fillWidth: true
          visible: votes_screen.notVoted.known === true
          spacing: 6

          RowLayout
          {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4

            PlainLabel
            {
              objectName: "pollNotVotedHeading"
              Layout.fillWidth: true
              wrapMode: Text.WordWrap
              font.bold: true
              color: theme.textPrimaryColor
              text: not_voted_section.closed ? qsTr( "Did not vote" ) : qsTr( "Not voted yet" )
              Accessible.role: Accessible.Heading
              Accessible.name: not_voted_section.closed ? qsTr( "Did not vote, %n person(s)", "", not_voted_section.voters.length )
                                                        : qsTr( "Not voted yet, %n person(s)", "", not_voted_section.voters.length )
            }

            PlainLabel
            {
              color: theme.textSecondaryColor
              font.pointSize: theme.fontSizeCaption
              text: not_voted_section.voters.length
              visible: not_voted_section.voters.length > 0
              Accessible.ignored: true
            }
          }

          SettingsSection
          {
            objectName: "pollNotVotedList"
            Layout.fillWidth: true
            visible: not_voted_section.voters.length > 0

            Repeater
            {
              model: not_voted_section.voters
              delegate: PollVoterRow {}
            }
          }

          Label
          {
            objectName: "pollEveryoneVotedText"
            textFormat: Text.PlainText
            Layout.fillWidth: true
            Layout.leftMargin: 4
            visible: not_voted_section.voters.length === 0
            color: theme.textSecondaryColor
            font.pointSize: theme.fontSizeCaption
            font.italic: themeController.drawsItalic( text, themeController.fontRevision )
            text: qsTr( "Everyone voted" )
            wrapMode: Text.Wrap
          }
        }
      }
    }
  }
}
