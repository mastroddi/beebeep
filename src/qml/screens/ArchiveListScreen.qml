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
import "../components/ArchiveText.js" as ArchiveText
import "../components/ListKeyboard.js" as ListKeyboard

// "Archive": the chats put away from the chat list first -- archived by
// the user, or a hidden peer's -- each opening its ordinary conversation,
// then the chats of BeeBEEP 5.x imported read only, one row per archive,
// the most recent first, each opening the viewer in the same column. A
// heading names each part only while both are there.
Item
{
  id: archive_list_screen
  objectName: "archiveListScreen"

  readonly property bool hasArchivedChats: chatListModel.archivedChatCount > 0
  readonly property bool hasLegacyArchives: chatArchiveListModel.count > 0

  /** An archive to open by its title, set from outside (a screenshot's scene): opened over this list. */
  property string openedTitle
  onOpenedTitleChanged:
  {
    const archive_id = chatArchiveListModel.archiveIdOf( archive_list_screen.openedTitle )
    if( archive_id.length > 0 )
      archive_list_screen.openArchive( archive_id )
  }

  function openArchive( archive_id )
  {
    archive_list_screen.StackView.view.push( Qt.resolvedUrl( "ArchiveViewerScreen.qml" ), { archiveId: archive_id } )
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      //: A title: the noun, the list of archived chats.
      title: qsTr( "Archive" )
      subtitle: archive_list_screen.hasArchivedChats ? "" : qsTr( "From BeeBEEP 5.x, read only" )
      onBackRequested: archive_list_screen.StackView.view.back()
    }

    ListView
    {
      id: archive_list_view
      objectName: "archiveListView"
      Layout.fillWidth: true
      Layout.maximumWidth: archive_list_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: chatArchiveListModel
      activeFocusOnTab: true
      keyNavigationEnabled: true
      // The row the arrows reach shows the keyboard's focus; the list moves by itself.
      Keys.onPressed: ( event ) => ListKeyboard.showRowReached( archive_list_view, event )
      Accessible.role: Accessible.List
      //: A title: the noun, the list of archived chats.
      Accessible.name: qsTr( "Archive" )

      // The archived chats, above the 5.x archives: few, so a Repeater.
      header: ColumnLayout
      {
        width: archive_list_view.width
        spacing: 0

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          visible: archive_list_screen.hasArchivedChats && archive_list_screen.hasLegacyArchives
          //: A title or section name: the noun.
          text: qsTr( "Chats" )
          wrapMode: Text.Wrap
          leftPadding: theme.pageMargin
          rightPadding: theme.pageMargin
          topPadding: 12
          bottomPadding: 6
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          font.weight: Font.DemiBold
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }

        Repeater
        {
          model: archivedChatListModel

          delegate: ChatListDelegate
          {
            id: archived_chat_row
            objectName: "archivedChatRow"
            Layout.fillWidth: true
            focusPolicy: Qt.StrongFocus
            Accessible.role: Accessible.Button
            Keys.onReturnPressed: archived_chat_row.clicked()
            Keys.onEnterPressed: archived_chat_row.clicked()
            // Over this list, in the same column, like an archive's viewer:
            // back comes here again, not to the chat list.
            onClicked: archive_list_screen.StackView.view.push( Qt.resolvedUrl( "ConversationScreen.qml" ),
              { chatId: model.chatId, chatTitle: model.title,
                chatColorHex: model.colorHex, chatAvatarVersion: model.avatarVersion } )
            onContextMenuRequested: function( x, y ) { chat_row_menu.openFor( archived_chat_row, x, y, model.chatId, model.isDefaultChat ) }
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          visible: archive_list_screen.hasArchivedChats && archive_list_screen.hasLegacyArchives
          text: qsTr( "From BeeBEEP 5.x, read only" )
          wrapMode: Text.Wrap
          leftPadding: theme.pageMargin
          rightPadding: theme.pageMargin
          topPadding: 16
          bottomPadding: 6
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          font.weight: Font.DemiBold
          Accessible.role: Accessible.Heading
          Accessible.name: text
        }
      }

      delegate: ItemDelegate
      {
        id: archive_row

        required property int index
        required property string archiveId
        required property string title
        required property int entryCount
        required property var firstAt
        required property var lastAt

        readonly property string detailText: ArchiveText.summary( entryCount, firstAt, lastAt, appController.languageLocale )

        width: ListView.view.width
        padding: 0
        topPadding: 10
        bottomPadding: 10
        leftPadding: theme.pageMargin
        rightPadding: theme.pageMargin
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: title
        Accessible.description: detailText
        Accessible.onPressAction: archive_row.clicked()
        onClicked: archive_list_screen.openArchive( archiveId )
        Keys.onReturnPressed: archive_row.clicked()
        Keys.onEnterPressed: archive_row.clicked()

        background: Rectangle
        {
          color: archive_row.down ? theme.accentSoftColor : theme.surfaceColor

          Rectangle
          {
            height: 1
            anchors.left: parent.left
            anchors.leftMargin: archive_row.leftPadding + theme.avatarListSize + 12
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            color: theme.dividerColor
            Accessible.ignored: true
          }

          // The keyboard's focus (a tap never gives it), as on the settings rows.
          Rectangle
          {
            objectName: "focusRing"
            visible: archive_row.visualFocus
            anchors.fill: parent
            anchors.margins: 2
            radius: 4
            color: "transparent"
            border.width: 2
            border.color: theme.accentColor
          }
        }

        contentItem: RowLayout
        {
          spacing: 12

          Rectangle
          {
            Layout.preferredWidth: theme.avatarListSize
            Layout.preferredHeight: theme.avatarListSize
            radius: width / 2
            color: theme.honeySoftColor
            Accessible.ignored: true

            Icon
            {
              anchors.centerIn: parent
              name: "archive"
              size: 22
              color: theme.textOnHoneyColor
            }
          }

          ColumnLayout
          {
            Layout.fillWidth: true
            spacing: 3

            PlainLabel
            {
              Layout.fillWidth: true
              text: archive_row.title
              elide: Text.ElideRight
              color: theme.textPrimaryColor
              font.weight: Font.DemiBold
            }

            PlainLabel
            {
              Layout.fillWidth: true
              text: archive_row.detailText
              elide: Text.ElideRight
              color: theme.textSecondaryColor
              font.pointSize: theme.fontSizeCaption
            }
          }

          Icon
          {
            name: "chevron-right"
            mirrorInRtl: true
            size: 20
            color: theme.textSecondaryColor
            Accessible.ignored: true
          }
        }
      }

      Label
      {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        width: parent.width - 48
        visible: archive_list_view.count === 0 && !archive_list_screen.hasArchivedChats
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr( "No archived chats." )
        color: theme.textSecondaryColor
      }
    }
  }

  // The archived chats' context menu: unarchive, mute.
  ChatRowMenu
  {
    id: chat_row_menu
    onOwnWindowRequested: function( chatId ) { archive_list_screen.StackView.view.ownWindowRequested( chatId ) }
  }
}
