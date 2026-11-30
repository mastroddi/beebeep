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

// A poll inside its message's bubble (MessageBubble.qml): the question in
// bold, "Select one" or "Select one or more", then each answer as a row --
// its mark, its text, how many chose it and up to three of them, a bar as
// long as its share of the voters -- and at the foot how many voted and
// "View votes", and while the local user may vote and has not, "You have
// not voted yet". **The counts show before voting** (WhatsApp). A tap on an
// answer is the whole gesture: it chooses it, or takes it back
// (ChatMessageListModel::togglePollAnswer(), where the rule lives).
// Closed, the card says "Final results" and no row is a control any more.
//
// **Never by colour alone**: the chosen answer's mark is filled and holds a
// check, the bar has its number beside it, and each row's accessible name
// says the answer, its votes, its share and whether it is chosen. The
// questionnaire will reuse these rows.
Item
{
  id: poll_card

  /** The poll as ChatMessageListModel's PollRole carries it. */
  property var fields: ({})
  /** The question: the message's own text. */
  property string question
  /** True on the sender's own bubble: the bars take the accent's strong shade. */
  property bool onOwnBubble: false
  /** The secondary words of the card: the bubble passes the shade readable on its own ground. */
  property color secondaryWordsColor: theme.textSecondaryColor
  readonly property bool closed: poll_card.fields.closed === true
  readonly property bool multiple: poll_card.fields.multipleAnswers === true
  readonly property var answers: poll_card.fields.answers || []
  readonly property int voterCount: poll_card.fields.voterCount || 0
  /** The widest a row asks for: the bubble sizes itself by it, up to its cap. */
  readonly property real naturalWidth: Math.max( 260, question_text.implicitWidth )

  /** An answer was tapped: its index, from 0. */
  signal answerToggled( int index )
  /** "View votes" was pressed. */
  signal votesRequested()

  implicitHeight: card_column.implicitHeight

  Column
  {
    id: card_column
    width: parent.width
    spacing: 8

    PlainText
    {
      id: question_text
      objectName: "pollQuestionText"
      width: parent.width
      wrapMode: Text.Wrap
      color: theme.textPrimaryColor
      font.bold: true
      text: poll_card.question
      Accessible.role: Accessible.Heading
      Accessible.name: text
    }

    PlainText
    {
      objectName: "pollHintText"
      width: parent.width
      wrapMode: Text.Wrap
      color: poll_card.secondaryWordsColor
      font.pointSize: theme.fontSizeCaption
      text: poll_card.closed ? qsTr( "Final results" ) : poll_card.multiple ? qsTr( "Select one or more" ) : qsTr( "Select one" )
    }

    Repeater
    {
      model: poll_card.answers

      delegate: AbstractButton
      {
        id: answer_row
        required property var modelData
        required property int index
        readonly property bool chosen: answer_row.modelData.chosen === true
        readonly property int count: answer_row.modelData.count || 0
        readonly property int percent: answer_row.modelData.percent || 0

        objectName: "pollAnswerRow" + answer_row.index
        width: card_column.width
        enabled: !poll_card.closed
        checkable: false
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        padding: 4
        Accessible.role: poll_card.multiple ? Accessible.CheckBox : Accessible.RadioButton
        Accessible.checkable: true
        Accessible.checked: answer_row.chosen
        Accessible.name: answer_row.chosen
                         ? qsTr( "%1, %n vote(s), %2 percent, chosen", "", answer_row.count ).arg( answer_row.modelData.text ).arg( answer_row.percent )
                         : qsTr( "%1, %n vote(s), %2 percent", "", answer_row.count ).arg( answer_row.modelData.text ).arg( answer_row.percent )
        onClicked: poll_card.answerToggled( answer_row.index )

        background: Rectangle
        {
          radius: theme.chipRadius
          color: answer_row.hovered && answer_row.enabled ? theme.accentSoftColor : "transparent"
          border.width: answer_row.visualFocus ? 2 : 0
          border.color: theme.accentColor
        }

        contentItem: ColumnLayout
        {
          spacing: 4

          RowLayout
          {
            Layout.fillWidth: true
            spacing: 8

            // The mark: a circle for one answer, a square for several; filled with a check when chosen.
            Rectangle
            {
              Layout.alignment: Qt.AlignVCenter
              width: 20
              height: 20
              radius: poll_card.multiple ? 4 : 10
              color: answer_row.chosen ? theme.accentColor : "transparent"
              border.width: answer_row.chosen ? 0 : 2
              border.color: poll_card.closed ? theme.textDisabledColor : theme.textSecondaryColor
              // Closed, only the chosen answer keeps its mark; the others keep its room, aligned.
              opacity: !poll_card.closed || answer_row.chosen ? 1 : 0

              Icon
              {
                anchors.centerIn: parent
                visible: answer_row.chosen
                name: "check"
                size: 14
                color: theme.textOnAccentColor
              }
            }

            PlainText
            {
              Layout.fillWidth: true
              wrapMode: Text.Wrap
              color: theme.textPrimaryColor
              text: answer_row.modelData.text
            }

            Row
            {
              Layout.alignment: Qt.AlignVCenter
              spacing: -6
              Repeater
              {
                model: answer_row.modelData.voters || []
                delegate: AvatarImage
                {
                  required property var modelData
                  width: 20
                  height: 20
                  userId: modelData.userId
                  avatarVersion: modelData.avatarVersion
                  displayName: modelData.avatarName
                  colorHex: modelData.color
                  Accessible.ignored: true
                }
              }
            }

            PlainText
            {
              objectName: "pollAnswerCount" + answer_row.index
              Layout.alignment: Qt.AlignVCenter
              color: poll_card.secondaryWordsColor
              font.pointSize: theme.fontSizeCaption
              text: answer_row.count
            }
          }

          // The share of the voters, the bar under the answer.
          Rectangle
          {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            height: 6
            radius: 3
            color: theme.dividerColor

            Rectangle
            {
              width: parent.width * answer_row.percent / 100
              height: parent.height
              radius: parent.radius
              color: poll_card.onOwnBubble ? theme.accentStrongColor : theme.accentColor
            }
          }
        }
      }
    }

    RowLayout
    {
      width: parent.width
      spacing: 8

      PlainText
      {
        objectName: "pollVoterCountText"
        Layout.fillWidth: true
        color: poll_card.secondaryWordsColor
        font.pointSize: theme.fontSizeCaption
        text: poll_card.voterCount === 0 ? qsTr( "No votes yet" ) : qsTr( "%n vote(s)", "", poll_card.voterCount )
        elide: Text.ElideRight
      }

      ActionButton
      {
        objectName: "pollViewVotesButton"
        visible: poll_card.voterCount > 0
        iconName: "arrow-up-right"
        text: qsTr( "View votes" )
        onClicked: poll_card.votesRequested()
      }
    }

    // Said in words, never by an empty mark alone: gone at the first vote.
    Text
    {
      objectName: "pollNotVotedText"
      textFormat: Text.PlainText
      width: parent.width
      visible: poll_card.fields.awaitsMyVote === true
      wrapMode: Text.Wrap
      color: poll_card.secondaryWordsColor
      font.pointSize: theme.fontSizeCaption
      font.italic: themeController.drawsItalic( text, themeController.fontRevision )
      text: qsTr( "You have not voted yet" )
      Accessible.role: Accessible.StaticText
      Accessible.name: text
    }
  }
}
