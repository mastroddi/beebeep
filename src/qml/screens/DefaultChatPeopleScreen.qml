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
import "../components/ListKeyboard.js" as ListKeyboard

// Pushed by ConversationScreen.qml's header in BEEP, the room of whoever
// is online now: the people a message there reaches this instant
// (defaultChatReachModel over userListModel, Core::defaultChatReachableUsers()),
// each once, in the Users list's order (UserListSorting::byReachRoleNames()),
// one reached through a relay saying through whom. A tap on a person opens
// that person's page, as WhatsApp's group info does with a participant.
// The list follows arrivals and departures live; emptied while open, it
// says so instead of leaving a blank page.
//
// **Deliberately the people alone**: no settings and no actions of the
// room here -- its Chat options stay in the conversation's header, where
// they were before this page existed.
Item
{
  id: default_chat_people_screen
  objectName: "defaultChatPeopleScreen"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: appController.defaultChatTitle
      subtitle: qsTr( "%n reachable people", "", appController.defaultChatReach )
      onBackRequested: default_chat_people_screen.StackView.view.back()
    }

    Label
    {
      objectName: "defaultChatPeopleEmpty"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.margins: 24
      visible: people_list.count === 0
      text: qsTr( "Nobody is reachable now. A BEEP reaches whoever is online when it is sent." )
      wrapMode: Text.WordWrap
      horizontalAlignment: Text.AlignHCenter
      color: theme.textSecondaryColor
    }

    ListView
    {
      id: people_list
      objectName: "defaultChatPeopleList"
      Layout.fillWidth: true
      Layout.maximumWidth: default_chat_people_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: defaultChatReachModel
      // The row the arrows reach shows the keyboard's focus; the list moves by itself.
      Keys.onPressed: ( event ) => ListKeyboard.showRowReached( people_list, event )

      // One control per person for a screen reader and the keyboard: its
      // name the person's, its description the line under it, the row
      // inside silent so nothing is said twice.
      delegate: AbstractButton
      {
        id: person_button
        required property var model
        required property int index
        //: Under a person in the list of who a BEEP reaches: the relay that carries it there. %1 is the relay's name.
        readonly property string relayLine: model.relayName.length > 0 ? qsTr( "through %1" ).arg( model.relayName ) : ""

        objectName: "defaultChatPersonRow"
        width: ListView.view.width
        implicitHeight: person_row.implicitHeight
        padding: 0
        focusPolicy: Qt.StrongFocus
        hoverEnabled: false
        Accessible.role: Accessible.Button
        Accessible.name: model.displayName
        Accessible.description: person_button.relayLine
        Accessible.onPressAction: person_button.clicked()
        Keys.onReturnPressed: person_button.clicked()
        Keys.onEnterPressed: person_button.clicked()
        onClicked: default_chat_people_screen.StackView.view.push( Qt.resolvedUrl( "ContactDetailScreen.qml" ), { userId: person_button.model.userId } )

        background: Rectangle
        {
          color: person_button.down ? theme.accentSoftColor : "transparent"
        }

        contentItem: MemberRow
        {
          id: person_row
          userId: person_button.model.userId
          avatarVersion: person_button.model.avatarVersion
          displayName: person_button.model.displayName
          colorHex: person_button.model.colorHex
          subtitle: person_button.relayLine
          showDivider: person_button.index < people_list.count - 1
          accessibleSilent: true
        }

        // The keyboard's focus (a tap never gives it), as on the conversation's header.
        Rectangle
        {
          objectName: "focusRing"
          visible: person_button.visualFocus
          anchors.fill: parent
          anchors.margins: 2
          radius: 4
          color: "transparent"
          border.width: 2
          border.color: theme.accentColor
        }
      }
    }
  }
}
