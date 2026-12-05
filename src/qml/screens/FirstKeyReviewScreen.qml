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
import "../components/DateTimeFormat.js" as DateTimeFormat

// The colleagues who moved to the new BeeBEEP, their first key waiting for
// the person: one card each, saying when and from where the key came, with
// "It's <name>" and "Not <name>". A card whose BeeBEEP 5.x is online right
// now from elsewhere says so in words: "Confirm all" leaves it for the
// person. The page closes once nothing waits. Opened from the top bar.
Item
{
  id: first_key_review_screen
  objectName: "firstKeyReviewScreen" // Shell.showFirstKeyReview() finds it on top

  Connections
  {
    target: firstKeyReviewController
    function onKeysChanged()
    {
      if( firstKeyReviewController.count === 0 )
        first_key_review_screen.StackView.view.back()
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      objectName: "firstKeyReviewHeader"
      Layout.fillWidth: true
      //: The page listing the colleagues who moved from BeeBEEP 5.x to the new BeeBEEP, to confirm each one.
      title: qsTr( "Moved to the new BeeBEEP" )
      onBackRequested: first_key_review_screen.StackView.view.back()
    }

    Flickable
    {
      id: flickable
      objectName: "firstKeyReviewFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, first_key_review_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 16

        PlainLabel
        {
          objectName: "firstKeyReviewExplanation"
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          color: theme.textPrimaryColor
          //: No pronoun for the colleagues: the sentence reads the same for one or many, in any language.
          text: qsTr( "Each colleague below used BeeBEEP 5.x and now appears with the new BeeBEEP. Messages to each one wait until you confirm who it is. If you are not sure, ask in person." )
        }

        Repeater
        {
          model: firstKeyReviewController.keys

          delegate: Rectangle
          {
            id: key_card
            required property var modelData
            readonly property string name: modelData.name
            objectName: "firstKeyCard_" + modelData.userId
            Layout.fillWidth: true
            implicitHeight: card_column.implicitHeight + 24
            radius: theme.cardRadius
            color: theme.surfaceColor
            border.width: 1
            border.color: theme.dividerColor
            // One group per colleague, named by them: a screen reader says whose card the buttons are on.
            Accessible.role: Accessible.Grouping
            Accessible.name: key_card.name

            ColumnLayout
            {
              id: card_column
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.top: parent.top
              anchors.margins: 12
              spacing: 8

              PlainLabel
              {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.textPrimaryColor
                font.weight: Font.DemiBold
                text: key_card.name
              }

              PlainLabel
              {
                objectName: "firstKeyWhenWhere"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.textPrimaryColor
                text: key_card.modelData.overBluetooth
                  //: %1 is when (a time today, "Yesterday, 10:05" or a date and time).
                  ? qsTr( "Moved to the new BeeBEEP %1, nearby over Bluetooth." ).arg( DateTimeFormat.formatSmartTimestamp( key_card.modelData.since ) )
                  : key_card.modelData.fromHost.length > 0
                    //: %1 is when (a time today, "Yesterday, 10:05" or a date and time), %2 a network address such as 192.168.1.62.
                    ? qsTr( "Moved to the new BeeBEEP %1, from %2." ).arg( DateTimeFormat.formatSmartTimestamp( key_card.modelData.since ) ).arg( key_card.modelData.fromHost )
                    //: %1 is when (a time today, "Yesterday, 10:05" or a date and time).
                    : qsTr( "Moved to the new BeeBEEP %1." ).arg( DateTimeFormat.formatSmartTimestamp( key_card.modelData.since ) )
              }

              PlainLabel
              {
                objectName: "firstKeyFlag"
                visible: key_card.modelData.flagged
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.dangerColor
                font.weight: Font.DemiBold
                // In words, never by the colour alone.
                text: key_card.modelData.legacyOnlineFrom.length > 0
                  //: %1 is a network address such as 192.168.1.40.
                  ? qsTr( "Their BeeBEEP 5.x is online right now from %1." ).arg( key_card.modelData.legacyOnlineFrom )
                  : qsTr( "Their BeeBEEP 5.x is online right now." )
              }

              PlainLabel
              {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.textSecondaryColor
                //: %1 is the colleague's name.
                text: qsTr( "If it was not %1, do not confirm." ).arg( key_card.name )
              }

              // Flow, not RowLayout: two translated labels may not fit side by side on a phone.
              Flow
              {
                id: card_buttons
                Layout.fillWidth: true
                layoutDirection: Qt.RightToLeft
                spacing: 8

                ActionButton
                {
                  objectName: "firstKeyConfirmButton"
                  kind: "filled"
                  iconName: "check"
                  // The name in the word, never a pronoun: no language has to guess the colleague's gender.
                  //: The person confirms the colleague who moved to the new BeeBEEP is really that colleague; %1 is the colleague's name.
                  text: qsTr( "It's %1" ).arg( key_card.name )
                  // At most the card's width, a long name cut in its middle: its start and its end both stay readable.
                  width: Math.min( implicitWidth, card_buttons.width )
                  textElide: Text.ElideMiddle
                  onClicked: firstKeyReviewController.confirmKey( key_card.modelData.userId )
                }

                ActionButton
                {
                  objectName: "firstKeyRefuseButton"
                  iconName: "close"
                  //: The person says it is not the colleague: messages keep going to the colleague's BeeBEEP 5.x; %1 is the colleague's name.
                  text: qsTr( "Not %1" ).arg( key_card.name )
                  width: Math.min( implicitWidth, card_buttons.width )
                  textElide: Text.ElideMiddle
                  onClicked: firstKeyReviewController.refuseKey( key_card.modelData.userId )
                }
              }
            }
          }
        }

        ActionButton
        {
          objectName: "firstKeyConfirmAllButton"
          visible: firstKeyReviewController.count > 1
          enabled: !firstKeyReviewController.allFlagged
          Layout.alignment: Qt.AlignRight
          iconName: "check"
          //: Confirms every colleague on the page, except one whose BeeBEEP 5.x is online right now from elsewhere.
          text: qsTr( "Confirm all" )
          onClicked: firstKeyReviewController.confirmAll()
        }
      }
    }
  }
}
