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

// Every chat the local user can open, bound to the chatListFilterModel
// context property -- a PrefixFilterProxyModel wrapping the real
// chatListModel (see src/ui/PrefixFilterProxyModel.h's own comment), so
// the header's search field narrows the list by title and the filter
// pills (All / Unread / Groups) narrow it by a truthy role
// (requiredRoleName: "unreadCount" / "isGroup"), both without this
// screen needing any filtering logic of its own. Tapping a row opens
// ConversationScreen.qml through the Quick Controls attached property
// StackView.view (this screen's own ScreenStack: openConversation(), which
// the Shell answers in the Chats tab's right column). The header's "+"
// opens CreateGroupScreen.qml there too, through showDetail() (a name
// field, then
// chatListModel.createGroup(), see its own doc comment) -- membership
// is a separate, later action on the resulting GroupDetailScreen (the
// "create-then-add" decision), reached by that screen replace()ing
// itself once the group exists. A page, not a Dialog, since a name
// TextField is data entry, not a yes/no confirmation.
//
// FileTransfersScreen.qml's own entry point is the header's transfer
// icon, with a honey activity dot while fileTransferListModel.count >
// 0 -- that model is already scoped to non-terminal rows only
// (Offered/Accepted/Requesting/Transferring/Paused, see
// FileTransferListModel's own class comment), so the dot shows exactly
// while there is something pending or in progress. An icon rather than a
// full-width banner above the list: always reachable, a row of list
// space kept, and the dot is cue enough on a list whose rows already
// carry the unread state.
Item
{
  id: chats_screen

  /** A filter pill chosen by its word -- "all", "unread", "groups", "waiting" (while it shows) -- as a tap chooses it: the console's gui_show, for the screenshots. */
  property string filterChosen
  onFilterChosenChanged:
  {
    const index = [ "all", "unread", "groups", "waiting" ].indexOf( chats_screen.filterChosen )
    if( index >= 0 && index < chat_filter_pills.labels.length )
      chat_filter_pills.currentIndex = index
  }

  // Opens the list's search (ListSearchHeader.qml): the magnifier, typing, Ctrl+F through Shell.showSearch().
  function revealSearch( first_text )
  {
    if( chats_pinned_search.pinned )
      chats_pinned_search.reveal( first_text )
    else if( chats_list_view.headerItem )
      chats_list_view.headerItem.reveal( first_text )
  }

  // The unread chats the Chats tab led to last: the one only shown, the one opened.
  property var shownUnreadId: 0
  property var openedUnreadId: 0
  /** The list's current row is the unread chat just shown: the list stays where that row was brought into sight. */
  function unreadJustShown()
  {
    return chats_screen.shownUnreadId !== 0 && chats_list_view.currentIndex === chatListFilterModel.rowOf( "chatId", chats_screen.shownUnreadId )
  }

  // The badged Chats tab pressed (Shell.chooseTab()): the next unread chat
  // (chatListModel.nextUnreadChatId()) brought into view, and opened when
  // opens. from_elsewhere: the first one, the person comes from another tab.
  // A filter or a search that hides it is taken off: the badge counts it.
  // False when nothing is unread.
  function showNextUnread( opens, from_elsewhere )
  {
    const chat_id = chatListModel.nextUnreadChatId( from_elsewhere ? 0 : opens ? chats_screen.openedUnreadId : chats_screen.shownUnreadId )
    if( !chat_id )
      return false
    if( chatListFilterModel.rowOf( "chatId", chat_id ) < 0 )
    {
      chat_filter_pills.currentIndex = 0
      if( chats_list_view.headerItem )
        chats_list_view.headerItem.close()
    }
    const row = chatListFilterModel.rowOf( "chatId", chat_id )
    if( row >= 0 )
    {
      chats_list_view.currentIndex = row // the arrows go on from here
      chats_list_view.positionViewAtIndex( row, ListView.Contain )
    }
    chats_screen.shownUnreadId = chat_id
    if( opens )
    {
      chats_screen.openedUnreadId = chat_id
      const chat = chatListModel.chatAsMap( chat_id )
      chats_screen.StackView.view.openConversation(
        { chatId: chat.chatId, chatTitle: chat.title, chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion } )
    }
    return true
  }

  /** The keyboard in the list, when what had it is gone. */
  function takeFocus() { chats_list_view.forceActiveFocus() }

  /** The Archive's row is about to go to the side bar: the keyboard, if there, goes to the list. */
  function leaveArchiveRow()
  {
    if( archive_row.activeFocus )
      chats_screen.takeFocus()
  }

  // On the desktop the list holds the keyboard focus while its screen is
  // current, so typing reaches it and opens the search.
  StackView.onActivated:
  {
    if( Qt.platform.os !== "android" && Qt.platform.os !== "ios" )
      Qt.callLater( function() { chats_list_view.forceActiveFocus() } ) // after the tab button's own click focus
  }

  // The title part's height lines up the open chat's header beside the list.
  Binding
  {
    when: chats_screen.StackView.view !== null
    target: chats_screen.StackView.view
    property: "listHeaderHeight"
    value: chats_header.naturalTitleHeight
  }

  // A phone's keyboard open over a low list, its search open: the title and the pills go, the field and what it finds stay.
  LowRoom
  {
    id: low_room
    objectName: "lowRoom"
    height: chats_screen.height - page_edges.SafeArea.margins.top
    needed: chats_header.naturalTitleHeight - chats_header.SafeArea.margins.top + chats_header.contentHeightBelow + 56 + theme.avatarListSize + 20 // the field and one row
  }
  Item { id: page_edges; anchors.fill: parent } // its safe area is the page's, which the header's own margin is not once moved
  readonly property bool searchAlone: low_room.stage > 0 && !!chats_list_view.headerItem && chats_list_view.headerItem.shown

  ColumnLayout
  {
    anchors.fill: parent
    anchors.topMargin: chats_screen.searchAlone ? page_edges.SafeArea.margins.top : 0
    spacing: 0

    ScreenHeader
    {
      id: chats_header
      visible: !chats_screen.searchAlone
      objectName: "chatsHeader"
      Layout.fillWidth: true
      //: A title or section name: the noun.
      title: qsTr( "Chats" )
      alignedTitleHeight: chats_screen.StackView.view ? chats_screen.StackView.view.detailHeaderHeight : 0

      actions: [
        // On a computer only (a phone or a tablet pulls), without the field always in sight, while the list is longer than the window and its search is
        // closed (ListSearchHeader.qml).
        IconButton
        {
          objectName: "chatsSearchButton"
          visible: !formFactor.isTouch && !chats_pinned_search.pinned && !!chats_list_view.headerItem && chats_list_view.headerItem.needed
                   && !chats_list_view.headerItem.shown
          name: "search"
          //: The verb: a button, or the hint of a search field.
          text: qsTr( "Search" )
          onClicked: chats_screen.revealSearch( "" )
        },
        IconButton
        {
          name: "transfer"
          showDot: fileTransferListModel.count > 0
          text: qsTr( "File transfers" )
          onClicked: chats_screen.StackView.view.showDetail( Qt.resolvedUrl( "FileTransfersScreen.qml" ) )
        },
        IconButton
        {
          // A group with a small +, as WhatsApp's and Telegram's new-group entry: a bare + promised a new chat.
          objectName: "newGroupButton"
          name: "group"
          text: qsTr( "New group" )
          onClicked: chats_screen.StackView.view.showDetail( Qt.resolvedUrl( "CreateGroupScreen.qml" ) )
        }
      ]

      // The search always in sight, over the pills: out of the list, which scrolls under it.
      PinnedSearchField
      {
        id: chats_pinned_search
        objectName: "chatsPinnedSearch"
        Layout.fillWidth: true
        list: chats_list_view
        //: The verb: a button, or the hint of a search field.
        placeholderText: qsTr( "Search" )
        onTextChanged: if( pinned || text.length === 0 ) chatListFilterModel.filterPrefix = text
      }

      // "Waiting" only while some chat has messages waiting to be sent: an
      // always-empty filter would be one more pill to read for nothing.
      FilterPills
      {
        id: chat_filter_pills
        objectName: "chatFilterPills"
        readonly property var roleNames: [ "", "unreadCount", "isGroup", "waitingCount" ]
        labels: chatListModel.anyWaiting ? [ qsTr( "All" ), qsTr( "Unread" ), qsTr( "Groups" ), qsTr( "Waiting" ) ]
                                         : [ qsTr( "All" ), qsTr( "Unread" ), qsTr( "Groups" ) ]
        // The last message gone while "Waiting" was chosen: back to All.
        onLabelsChanged: if( currentIndex >= labels.length ) currentIndex = 0
        onCurrentIndexChanged: chatListFilterModel.requiredRoleName = chat_filter_pills.roleNames[ currentIndex ]
      }
    }

    // "Archive", a row at the top while there is something in it and the side
    // bar has no icon for it (Shell.placeAsides()): the chats
    // the user archived (or whose peer was hidden), and the chats of
    // BeeBEEP 5.x imported read only -- whoever comes from the 5.x sees it
    // first. An archived chat's unread messages count here, not on the tab.
    ItemDelegate
    {
      id: archive_row
      objectName: "archiveRow"
      Layout.fillWidth: true
      visible: !chats_screen.searchAlone && !sideBar.archiveShown && ( chatListModel.archivedChatCount > 0 || chatArchiveListModel.count > 0 )
      padding: 0
      topPadding: 10
      bottomPadding: 10
      leftPadding: theme.pageMargin
      rightPadding: theme.pageMargin
      focusPolicy: Qt.StrongFocus
      Accessible.role: Accessible.Button
      //: A title: the noun, the list of archived chats.
      Accessible.name: qsTr( "Archive" )
      Accessible.description: chatListModel.archivedUnreadCount > 0
                              ? archive_preview.text + ". " + qsTr( "%n unread message(s)", "", chatListModel.archivedUnreadCount )
                              : archive_preview.text
      Accessible.onPressAction: archive_row.clicked()
      Keys.onReturnPressed: archive_row.clicked()
      Keys.onEnterPressed: archive_row.clicked()
      onClicked: chats_screen.StackView.view.showDetail( Qt.resolvedUrl( "ArchiveListScreen.qml" ) )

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

          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            //: A title: the noun, the list of archived chats.
            text: qsTr( "Archive" )
            elide: Text.ElideRight
            color: theme.textPrimaryColor
            font.weight: Font.DemiBold
            Accessible.ignored: true
          }

          PlainLabel
          {
            id: archive_preview
            Layout.fillWidth: true
            text: chatListModel.archivedChatCount === 0 ? qsTr( "From BeeBEEP 5.x, read only" )
                  : chatArchiveListModel.count === 0 ? qsTr( "%n archived chat(s)", "", chatListModel.archivedChatCount )
                  //: A count line: the archived chats plus the imported 5.x history.
                  : qsTr( "%n archived chat(s) and BeeBEEP 5.x", "", chatListModel.archivedChatCount )
            elide: Text.ElideRight
            color: theme.textSecondaryColor
            font.pointSize: theme.fontSizeCaption
            Accessible.ignored: true
          }
        }

        // The unread messages of the archived chats, or else how many are there.
        PlainLabel
        {
          objectName: "archiveRowCount"
          visible: chatListModel.archivedUnreadCount === 0
          text: chatListModel.archivedChatCount + chatArchiveListModel.count
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          Accessible.ignored: true
        }

        UnreadBadge
        {
          objectName: "archiveRowUnread"
          count: chatListModel.archivedUnreadCount
          Accessible.ignored: true
        }
      }
    }

    ListView
    {
      id: chats_list_view
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      model: chatListFilterModel
      focus: true
      activeFocusOnTab: true // in by Tab at the current row; from there the arrows
      // On a computer in sight while the list overflows, a phone's with the finger (PageScrollBar.qml).
      ScrollBar.vertical: PageScrollBar { objectName: "chatsScrollBar"; flickable: chats_list_view }

      // The current row, in sight at the bottom, stays in sight when the list gets shorter: the header grows by a
      // few pixels when its magnifier comes back, right after the row was brought there. **A list at its top stays
      // at its top**, unless that row is the unread chat just shown (showNextUnread()): a window made lower, where the
      // Archive and BEEP come back from the side bar, would scroll BEEP and the tip of the day out of sight.
      property real heightBefore: 0
      onHeightChanged:
      {
        const at_top = contentY <= originY + 1
        if( ( !at_top || chats_screen.unreadJustShown() ) && currentItem && height < heightBefore && currentItem.y >= contentY
            && currentItem.y + currentItem.height <= contentY + heightBefore )
          positionViewAtIndex( currentIndex, ListView.Contain )
        heightBefore = height
      }

      // A chat whose activity got newer slides to its place, the rows it
      // passes slide to make room, as Telegram's chat list does; a row
      // added or removed just appears or goes. The moved row keeps its
      // delegate, so the keyboard's place goes with it.
      move: Transition { NumberAnimation { properties: "y"; duration: 180; easing.type: Easing.OutCubic } }
      moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 180; easing.type: Easing.OutCubic } }

      // The search field, above the first row, only when the list needs it (ListSearchHeader.qml).
      header: ListSearchHeader
      {
        id: chats_search_header
        list: chats_list_view
        replaced: chats_pinned_search.pinned
        staysPut: () => chats_screen.unreadJustShown()
        //: The verb: a button, or the hint of a search field.
        placeholderText: qsTr( "Search" )
        onTextChanged: chatListFilterModel.filterPrefix = text
        // The tip of the day at the head of the list, scrolling away with it: at most once a day at the start, once
        // nothing is on top of the window, or the one the desktop's "Tip of the day" asked for.
        below: TipCard { spaceAbove: chats_search_header.shown ? 0 : 8 } // the open field has its own space under it
      }

      // Typing while the list has focus opens the search with that first character.
      Keys.onPressed: function( event )
      {
        ListKeyboard.showRowReached( chats_list_view, event )
        if( event.text.length > 0 && event.text.charCodeAt( 0 ) > 32
            && !( event.modifiers & ( Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier ) ) )
        {
          chats_screen.revealSearch( event.text )
          event.accepted = true
        }
      }

      delegate: ChatListDelegate
      {
        id: chat_row
        tellsArchived: true
        // Shell.qml decides whether this is a push over the list or a set
        // into the wide window's detail pane.
        onClicked: chats_screen.StackView.view.openConversation(
          { chatId: model.chatId, chatTitle: model.title,
            chatColorHex: model.colorHex, chatAvatarVersion: model.avatarVersion }
        )
        onContextMenuRequested: function( x, y ) { chat_row_menu.openFor( chat_row, x, y, model.chatId, model.isDefaultChat ) }
        onFilesDropped: ( urls ) => chats_screen.StackView.view.openConversation(
          { chatId: model.chatId, chatTitle: model.title,
            chatColorHex: model.colorHex, chatAvatarVersion: model.avatarVersion, stagedUrls: urls }
        )
      }
    }
  }

  // The rows' one context menu: archive, mute.
  ChatRowMenu
  {
    id: chat_row_menu
    onOwnWindowRequested: function( chatId ) { chats_screen.StackView.view.ownWindowRequested( chatId ) }
  }
}
