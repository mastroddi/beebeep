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
import QtQuick.Controls as QtControls // under a name: its own SearchField (Qt 6.10) would win over ours, SearchField.qml of this folder
import QtQuick.Layouts
import "ListKeyboard.js" as ListKeyboard

// One selector of who a message goes to (RecipientListModel): a search over
// both parts, the chats, then the people with no chat yet. **It chooses and
// sends nothing**: the screen that uses it keeps its own call to Core.
//
// One tap chooses (recipientChosen), or with multiSelect ticks the row
// (selectedChatIds, selectionChanged). A ticked row shows a check, never a
// colour alone; a person's presence is a filled or a hollow dot.
ColumnLayout
{
  id: recipient_picker

  /** Rows are ticked, and the caller's button sends. */
  property bool multiSelect: false
  /** The kinds this caller allows, of "chat", "group" and "contact". */
  property var allowedKinds: [ "chat", "group", "contact" ]
  /** With multiSelect, the chat ids ticked, in the order they were ticked. */
  property var selectedChatIds: []

  /** Without multiSelect, the one row tapped. */
  signal recipientChosen( var chat_id )
  signal selectionChanged()

  spacing: 0

  function isSelected( chat_id )
  {
    return recipient_picker.selectedChatIds.indexOf( chat_id ) !== -1
  }

  function choose( chat_id )
  {
    if( !recipient_picker.multiSelect )
    {
      recipient_picker.recipientChosen( chat_id )
      return
    }
    recipient_picker.selectedChatIds = recipient_picker.isSelected( chat_id )
      ? recipient_picker.selectedChatIds.filter( id => id !== chat_id )
      : recipient_picker.selectedChatIds.concat( [ chat_id ] )
    recipient_picker.selectionChanged()
  }

  // The model is one for the application: each picker starts it clean.
  Component.onCompleted:
  {
    recipientListModel.allowedKinds = recipient_picker.allowedKinds
    recipientListModel.searchText = ""
  }

  // enter: nothing to press: the list filters as it is typed
  SearchField
  {
    id: recipient_search
    objectName: "recipientSearch"
    Layout.fillWidth: true
    Layout.margins: theme.pageMargin
    placeholderText: qsTr( "Search chats and people" )
    Accessible.name: placeholderText
    onTextChanged: recipientListModel.searchText = text
  }

  ListView
  {
    id: recipient_list
    objectName: "recipientList"
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    model: recipientListModel
    // The row the arrows reach shows the keyboard's focus; the list moves by itself.
    Keys.onPressed: ( event ) => ListKeyboard.showRowReached( recipient_list, event )
    section.property: "section"
    section.delegate: PlainLabel
    {
      required property string section
      width: ListView.view ? ListView.view.width : implicitWidth
      leftPadding: theme.pageMargin
      rightPadding: theme.pageMargin
      topPadding: 12
      bottomPadding: 4
      font.bold: true
      color: theme.textSecondaryColor
      //: A title or section name: the noun.
      text: section === "chats" ? qsTr( "Chats" ) : qsTr( "People" )
    }

    delegate: QtControls.ItemDelegate
    {
      id: recipient_row
      objectName: "recipientRow"

      required property string kind
      required property var chatId
      required property string title
      required property string colorHex
      required property var avatarVersion
      required property bool online

      readonly property bool selected: recipient_picker.selectedChatIds.indexOf( chatId ) !== -1
      readonly property bool isPerson: kind !== "group"

      width: ListView.view ? ListView.view.width : implicitWidth
      padding: 0
      topPadding: 8
      bottomPadding: 8
      leftPadding: theme.pageMargin
      rightPadding: theme.pageMargin
      focusPolicy: Qt.StrongFocus
      text: title
      checkable: recipient_picker.multiSelect // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
      checked: recipient_row.selected
      onToggled: toggle()
      Accessible.role: recipient_picker.multiSelect ? Accessible.CheckBox : Accessible.Button
      Accessible.name: recipient_row.selected && !recipient_picker.multiSelect ? qsTr( "%1, selected" ).arg( title )
        : !recipient_row.isPerson ? title // a person says what their dot shows, with a chat or without one
        : online ? qsTr( "%1, online" ).arg( title ) : qsTr( "%1, offline" ).arg( title )
      //: Said first by a screen reader on a group's row and header, before the rest of what it reads.
      Accessible.description: kind === "group" ? qsTr( "Group." ) : ""
      Accessible.onPressAction: recipient_row.clicked()
      onClicked: recipient_picker.choose( chatId )

      background: Rectangle
      {
        color: recipient_row.down ? theme.accentSoftColor : theme.surfaceColor
        border.width: recipient_row.visualFocus ? 2 : 0
        border.color: theme.accentColor
      }

      contentItem: RowLayout
      {
        spacing: 12

        AvatarImage
        {
          Layout.preferredWidth: theme.avatarListSize
          Layout.preferredHeight: theme.avatarListSize
          Layout.alignment: Qt.AlignVCenter
          userId: recipient_row.chatId
          avatarVersion: recipient_row.avatarVersion
          displayName: recipient_row.title
          colorHex: recipient_row.colorHex
          Accessible.ignored: true
        }

        PlainLabel
        {
          Layout.fillWidth: true
          text: recipient_row.title
          elide: Text.ElideRight
          color: theme.textPrimaryColor
          Accessible.ignored: true
        }

        // Filled online, hollow offline: the shape says it, not only the colour.
        Rectangle
        {
          objectName: "recipientPresence"
          visible: recipient_row.isPerson
          Layout.preferredWidth: 10
          Layout.preferredHeight: 10
          radius: 5
          color: recipient_row.online ? theme.accentColor : "transparent"
          border.width: 1
          border.color: recipient_row.online ? theme.accentColor : theme.textSecondaryColor
        }

        // The tick: a check drawn, not a colour alone.
        Rectangle
        {
          objectName: "recipientTick"
          visible: recipient_picker.multiSelect
          Layout.preferredWidth: 24
          Layout.preferredHeight: 24
          radius: 12
          color: recipient_row.selected ? theme.accentColor : "transparent"
          border.width: recipient_row.selected ? 0 : 2
          border.color: theme.textSecondaryColor

          Icon
          {
            anchors.centerIn: parent
            visible: recipient_row.selected
            name: "check"
            size: 16
            color: theme.textOnAccentColor
          }
        }
      }
    }

    PlainLabel
    {
      objectName: "recipientNobodyFound"
      anchors.centerIn: parent
      visible: recipient_list.count === 0 && recipient_search.text.length > 0
      color: theme.textSecondaryColor
      text: qsTr( "Nobody found." )
    }
  }
}
