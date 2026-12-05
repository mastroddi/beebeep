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

// Live list of known remote peers, bound to the userListFilterModel
// context property -- a PrefixFilterProxyModel wrapping the real
// userListModel (see src/ui/PrefixFilterProxyModel.h's own comment), so
// the header's "Filter" field can narrow the list to display names
// starting with whatever's typed (case-insensitive) without this screen
// needing any filtering logic of its own. Every row-role access
// (ContactDelegate's own model.displayName etc.) works identically
// through the proxy -- only the ListView's own `model:` binding names it
// rather than userListModel directly.
//
// Tapping/touching a row opens the private chat directly (see
// ContactDelegate.qml's own comment); the row's (i) and its context menu
// (ContextMenu.qml: "Send message", "View details") open the user's
// details, in the tab's right column on a wide window. The header's "+" opens
// SearchUsersScreen.qml -- the single "find/add a user" entry point,
// covering every way to do that (Bluetooth/broadcast/multicast
// discovery, or connecting straight to a known host:port) on one page,
// not split across a Menu with two destinations: a "host/port" field
// pair with its own Connect button, wired to manualConnectController,
// sits alongside the discovery switches rather than instead of them --
// see SearchUsersScreen.qml's own header comment. A page,
// not a Dialog, per this app's own standing rule: real content --
// switches, fields, a real action -- never belongs in a
// yes/no-confirmation-only Dialog.
//
// **Empty, it explains itself**: someone who has met nobody here yet (no
// user listed at all) reads FirstContactPanel.qml -- in place of the list on
// a narrow window, in the right column beside it on a wide one
// (UsersPlaceholder.qml). Someone whose users are all offline is not a
// newcomer: one line says so, nothing more.
//
// **As the Chats list**: the filter pills always under the header (nobody
// listed, nothing to filter: none), so a chosen pill is always in sight; a
// pull past the top opens the "search by name" field, as typing and
// Ctrl+F do (ListSearchHeader.qml). The magnifier only on a computer
// (formFactor.isTouch: a phone or a tablet pulls), and only while the list
// is longer than the window and the search is closed.
//
// **Grouped by circle** (the Sort menu's "Group people by circle", offered
// while we have circles): userCircleSections repeats a person under each
// circle we share, "Others" last, and the proxy keeps each circle's rows
// together; each section has a header (CircleSectionHeader.qml) that
// folds its rows away. A search shows every section open, so that no
// person found hides inside a folded one.
//
// **"Search for users nearby"**, a header button on every platform: the
// same search as Find users' Search button, the ways its kept switches
// say. Disabled while a search runs or with every way off, its accessible
// description saying which; the searching line under the header answers it.
Item
{
  id: contacts_screen

  /** Nobody listed at all: the first-contact explanation, not an empty list. */
  readonly property bool newcomer: userListModel.count === 0
  /** The search field is open (or holds a text). */
  readonly property bool searchShown: !!contacts_list_view.headerItem && contacts_list_view.headerItem.shown
  /** Some way to search for users is on: the network, Bluetooth or multicast. */
  readonly property bool searchWayOn: appController.searchByNetwork || appController.searchByBluetooth || appController.searchByMulticast
  /** The right column sits beside this list and says what an empty list would. */
  readonly property bool besideDetail: contacts_screen.StackView.view?.besideDetail ?? false
  /** The circles whose sections are folded, by name: kept while their names are, for as long as the list lives. */
  property var foldedSections: ( {} )
  /** The Sort menu opened as its button opens it -- the console's gui_show, for the screenshots. */
  property bool sortMenuShown: false
  onSortMenuShownChanged: sortMenuShown ? sort_menu.open() : sort_menu.close()
  /** The option set as the Sort menu sets it -- the console's gui_show, for the screenshots. */
  property bool groupByCircleAsked: false
  onGroupByCircleAskedChanged: userCircleSections.groupByCircle = groupByCircleAsked

  /** True when section's rows are folded away now. */
  function isFolded( section )
  {
    if( !userCircleSections.grouped || userListFilterModel.filterPrefix.length > 0 )
      return false
    return !!contacts_screen.foldedSections[ userCircleSections.sectionTitles[ Number( section ) ] ]
  }

  function toggleFolded( section )
  {
    const title = userCircleSections.sectionTitles[ Number( section ) ]
    const folded = Object.assign( {}, contacts_screen.foldedSections )
    if( folded[ title ] )
      delete folded[ title ]
    else
      folded[ title ] = true
    contacts_screen.foldedSections = folded
  }

  /** The user's details: the tab's right column on a wide window, over the list otherwise. */
  function showDetails( user_id )
  {
    contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "ContactDetailScreen.qml" ), { userId: user_id } )
  }

  // staged_urls (optional): files dropped on the contact, waiting in the chat's strip.
  function openChat( user_id, display_name, color_hex, avatar_version, staged_urls )
  {
    contacts_screen.StackView.view.openConversation( { chatId: user_id, chatTitle: display_name, chatColorHex: color_hex, chatAvatarVersion: avatar_version,
                                                       stagedUrls: staged_urls } )
  }

  // The rows' one context menu: whoever it was opened on.
  ContextMenu
  {
    id: row_menu
    property var user: ( {} )
    entries: [
      { action: "message", text: qsTr( "Send message" ), icon: "chat" },
      { action: "details", text: qsTr( "View details" ), icon: "info" }
    ]
    onTriggered: function( action )
    {
      if( action === "message" )
        contacts_screen.openChat( row_menu.user.userId, row_menu.user.displayName, row_menu.user.colorHex, row_menu.user.avatarVersion )
      else if( action === "details" )
        contacts_screen.showDetails( row_menu.user.userId )
    }
  }

  // Opens the list's search (ListSearchHeader.qml): the magnifier, typing, Ctrl+F through Shell.showSearch().
  function revealSearch( first_text )
  {
    if( contacts_list_view.headerItem )
      contacts_list_view.headerItem.reveal( first_text )
  }

  // On the desktop the list holds the keyboard focus while its screen is
  // current, so typing reaches it and opens the search.
  StackView.onActivated:
  {
    if( Qt.platform.os !== "android" && Qt.platform.os !== "ios" )
      Qt.callLater( function() { contacts_list_view.forceActiveFocus() } ) // after the tab button's own click focus
  }

  // The title part's height lines up the page header beside the list.
  Binding
  {
    when: contacts_screen.StackView.view !== null
    target: contacts_screen.StackView.view
    property: "listHeaderHeight"
    value: users_header.naturalTitleHeight
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    ScreenHeader
    {
      id: users_header
      Layout.fillWidth: true
      title: qsTr( "Users" )
      alignedTitleHeight: contacts_screen.StackView.view ? contacts_screen.StackView.view.detailHeaderHeight : 0

      actions: [
        // On a computer only, while the list is longer than the window and its search is closed (ListSearchHeader.qml).
        IconButton
        {
          objectName: "usersSearchButton"
          visible: !formFactor.isTouch && !contacts_screen.newcomer && !!contacts_list_view.headerItem
                   && contacts_list_view.headerItem.needed && !contacts_list_view.headerItem.shown
          name: "search"
          //: The verb: a button, or the hint of a search field.
          text: qsTr( "Search" )
          onClicked: contacts_screen.revealSearch( "" )
        },
        // The search Find users' Search button starts, the ways its switches say; the searching line answers it.
        IconButton
        {
          objectName: "usersNetworkSearchButton"
          name: "person-search"
          text: qsTr( "Search for users nearby" )
          enabled: !appController.isSearching && contacts_screen.searchWayOn
          Accessible.description: appController.isSearching ? qsTr( "A search is running" )
                                  : !contacts_screen.searchWayOn ? qsTr( "Every way to search is off" ) : ""
          onClicked: appController.searchUsersAgain()
        },
        // The list's order: online, favorites, name -- or by name alone;
        // kept across starts.
        IconButton
        {
          id: sort_button
          name: "sort"
          text: qsTr( "Sort" )
          onClicked: sort_menu.open()

          Menu
          {
            id: sort_menu
            y: sort_button.height
            // As wide as its widest item, not Qt's fixed default: a longer translation is never elided; at most the screen.
            width:
            {
              let widest = 0
              for( let i = 0; i < sort_menu.count; ++i )
              {
                const item = sort_menu.itemAt( i )
                if( item && item.visible )
                  widest = Math.max( widest, item.implicitWidth )
              }
              return Math.min( Math.max( sort_menu.implicitWidth, widest + sort_menu.leftPadding + sort_menu.rightPadding ), contacts_screen.width - 16 )
            }

            MenuItem
            {
              text: qsTr( "Online first" )
              checkable: true
              checked: !userListSorting.byName
              onTriggered: userListSorting.byName = false
            }
            MenuItem
            {
              text: qsTr( "By name" )
              checkable: true
              checked: userListSorting.byName
              onTriggered: userListSorting.byName = true
            }
            // Only while we have circles; kept across starts either way.
            MenuSeparator
            {
              visible: userCircleSections.available
              height: visible ? implicitHeight : 0
            }
            MenuItem
            {
              objectName: "groupByCircleItem"
              visible: userCircleSections.available
              height: visible ? implicitHeight : 0
              text: qsTr( "Group people by circle" )
              checkable: true
              checked: userCircleSections.groupByCircle
              onTriggered: userCircleSections.groupByCircle = checked
            }
          }
        },
        IconButton
        {
          name: "person-add"
          text: qsTr( "Find or add users" )
          onClicked: contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "SearchUsersScreen.qml" ) )
        }
      ]

      FilterPills
      {
        id: user_pills
        objectName: "usersFilterPills"
        visible: !contacts_screen.newcomer
        labels: [ qsTr( "All" ), qsTr( "Contacts" ), qsTr( "Online" ), qsTr( "Favorites" ), qsTr( "Blocked" ) ]
        onCurrentIndexChanged: userListFilterModel.requiredRoleName =
          [ "", "isContact", "isReachable", "isFavorite", "isBlocked" ][ currentIndex ]
      }
    }

    // The header's status line: "Looking for BeeBEEP nearby... N online"
    // while appController says so -- at startup, on a network change, on a
    // manual search, until the reachable set has been quiet
    // (SmartSearchingLine). What makes a user think BeeBEEP is not working
    // is an empty list, or one that has stopped, not an incomplete one.
    // "Connection problems" is a state of the whole window: Shell.qml's
    // banner on top. A BusyIndicator, not the tinted bee: the style already
    // themes and animates it, the bee would need an animation of its own.
    // Not a toast, not a GIF, not on Core's tick.
    Rectangle
    {
      id: status_line

      Layout.fillWidth: true
      // The first-contact explanation in place of the list already says it is looking.
      visible: appController.searchingForPeers && !( contacts_screen.newcomer && !contacts_screen.besideDetail )
      height: visible ? status_line_row.implicitHeight + 12 : 0
      color: theme.infoBannerColor
      border.color: theme.infoBannerBorderColor
      border.width: visible ? 1 : 0

      RowLayout
      {
        id: status_line_row
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 8

        BusyIndicator
        {
          running: status_line.visible
          implicitWidth: 20
          implicitHeight: 20
          padding: 0
        }

        PlainLabel
        {
          Layout.fillWidth: true
          text: qsTr( "Looking for BeeBEEP nearby... %n online", "", userListModel.onlineCount )
          color: theme.accentColor
          font.bold: true
          font.pixelSize: 13
          elide: Text.ElideRight
        }
      }
    }

    // Users listed, none of them online: not a newcomer, so one line and
    // no first-contact explanation. Not while the line above is searching.
    // Someone heard over Bluetooth is counted as reachable -- a message to
    // them dials -- in BeeBEEP's word (BEEP's "reachable people").
    // A notice of its own, tinted and bordered as the others: a plain line
    // on the screen's ground read as one block with the search under it.
    NoticeBar
    {
      objectName: "nobodyOnlineLine"
      visible: !contacts_screen.newcomer && userListModel.onlineCount === 0 && !status_line.visible
      //: The Users list's notice when nobody is online but some contacts are heard nearby over Bluetooth: a message to them can still go.
      text: userListModel.nearbyCount > 0 ? qsTr( "Nobody online. %n reachable.", "", userListModel.nearbyCount )
                                          : qsTr( "Nobody on your list is online right now." )
    }

    // Nobody met yet, on a narrow window: the explanation in place of the list.
    FirstContactPanel
    {
      objectName: "firstContactPanel"
      Layout.fillWidth: true
      Layout.fillHeight: true
      visible: contacts_screen.newcomer && !contacts_screen.besideDetail
      readableWidth: Math.min( 480, contacts_screen.StackView.view?.readableWidth ?? 480 )
      onAddUserRequested: function( host_prefix )
      {
        contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "SearchUsersScreen.qml" ), { hostPrefix: host_prefix } )
      }
    }

    ListView
    {
      id: contacts_list_view
      Layout.fillWidth: true
      Layout.fillHeight: true
      // Empty beside the right column that explains it, on a wide window.
      visible: !( contacts_screen.newcomer && !contacts_screen.besideDetail )
      clip: true
      model: userListFilterModel
      focus: true

      // The search field, above the first row, only when the list needs it (ListSearchHeader.qml).
      header: ListSearchHeader
      {
        list: contacts_list_view
        //: The verb: a button, or the hint of a search field.
        placeholderText: qsTr( "Search" )
        onTextChanged: userListFilterModel.filterPrefix = text
      }

      // Typing while the list has focus opens the search with that first character.
      Keys.onPressed: function( event )
      {
        if( event.text.length > 0 && event.text.charCodeAt( 0 ) > 32
            && !( event.modifiers & ( Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier ) ) )
        {
          contacts_screen.revealSearch( event.text )
          event.accepted = true
        }
      }

      // Grouped by circle: a header over each circle's rows, which it folds.
      section.property: userCircleSections.grouped ? "circleSection" : ""
      section.criteria: ViewSection.FullString
      section.delegate: CircleSectionHeader
      {
        required property string section

        objectName: "circleSectionHeader"
        width: contacts_list_view.width
        title: userCircleSections.sectionTitles[ Number( section ) ] ?? ""
        isCircle: Number( section ) < userCircleSections.sectionTitles.length - 1
        // Read again as rows come and go: a search, a pill, someone arriving.
        count: { contacts_list_view.count; return userListFilterModel.countOf( "circleSection", section ) }
        folded: contacts_screen.isFolded( section )
        onClicked: contacts_screen.toggleFolded( section )
      }

      delegate: ContactDelegate
      {
        id: contact_row
        // A folded section's rows take no room and no focus.
        visible: !contacts_screen.isFolded( model.circleSection )
        height: visible ? implicitHeight : 0
        // The chat opens in the Chats tab, whichever width (Shell.openConversation()).
        onClicked: contacts_screen.openChat( model.userId, model.displayName, model.colorHex, model.avatarVersion )
        onDetailsRequested: contacts_screen.showDetails( model.userId )
        onFilesDropped: ( urls ) => contacts_screen.openChat( model.userId, model.displayName, model.colorHex, model.avatarVersion, urls )
        onContextMenuRequested: function( x, y )
        {
          row_menu.user = { userId: model.userId, displayName: model.displayName, colorHex: model.colorHex, avatarVersion: model.avatarVersion }
          row_menu.popupAt( contact_row, x, y )
        }
      }

      // A child of the ListView itself, not a sibling of the outer Item --
      // anchors.centerIn requires a sibling or parent/child relationship
      // with its target (QML anchoring rule). Users listed, but none under
      // the chosen pill (no one blocked, no favourite yet).
      Label
      {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        visible: !contacts_screen.newcomer && contacts_list_view.count === 0 && userListFilterModel.filterPrefix.length === 0
        text: qsTr( "Nobody to show here." )
        color: theme.textSecondaryColor
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        width: parent.width * 0.8
      }

      PlainLabel
      {
        anchors.centerIn: parent
        visible: contacts_list_view.count === 0 && userListFilterModel.filterPrefix.length > 0
        text: qsTr( "No contact starts with \"%1\"." ).arg( userListFilterModel.filterPrefix )
        color: theme.textSecondaryColor
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        width: parent.width * 0.8
      }
    }
  }
}
