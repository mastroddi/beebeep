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
import "../components/IconSource.js" as IconSource
import "../components/MenuInk.js" as MenuInk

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
// SearchUsersScreen.qml, "Add users": somebody's address, or a network to
// look in. A page, not a Dialog, per this app's own standing rule: real
// content -- fields, a real action -- never belongs in a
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
// **"Refresh users"**, a header button on every platform: the
// same search as Find users' Search button, the ways its kept switches
// say. Disabled while a search runs or with every way off, its accessible
// description saying which; the searching line under the header answers it.
Item
{
  id: contacts_screen

  /** Nobody listed at all: the first-contact explanation, not an empty list. */
  readonly property bool newcomer: userListModel.count === 0
  /** The search field is open (or holds a text). */
  readonly property bool searchShown: users_pinned_search.pinned ? users_pinned_search.text.length > 0
                                                                 : !!contacts_list_view.headerItem && contacts_list_view.headerItem.shown
  /** Some way to search for users is on: the network, Bluetooth or multicast. */
  readonly property bool searchWayOn: appController.searchByNetwork || appController.searchByBluetooth || appController.searchByMulticast
  /** The right column sits beside this list and says what an empty list would. */
  readonly property bool besideDetail: contacts_screen.StackView.view?.besideDetail ?? false
  /** The circles whose sections are folded, by name: kept while their names are, for as long as the list lives. */
  property var foldedSections: ( {} )
  /** The list's selection runs (UserSelection): the bar takes the title line's place. */
  readonly property bool selecting: userSelection.active
  /** The three-dots menu opened as its button opens it -- the console's gui_show, for the screenshots. */
  property bool sortMenuShown: false
  onSortMenuShownChanged: sortMenuShown ? sort_menu.open() : sort_menu.close()
  /** The names ticked, the selection running; none ends it -- the console's gui_show, for the screenshots. */
  property var selectionShown: []
  onSelectionShownChanged: selectionShown.length > 0 ? userSelection.selectNamed( selectionShown ) : userSelection.end()
  /** The confirmation of an action on the selection open (UserSelectionAction), -1 for none -- the console's gui_show, for the screenshots. */
  property int selectionConfirmShown: -1
  // On the next turn: the console sets its properties in their names' order, this one before selectionShown.
  onSelectionConfirmShownChanged: if( selectionConfirmShown >= 0 ) Qt.callLater( contacts_screen.confirmSelection, selectionConfirmShown )
  /** The row menu open on the person of that name, "" for none -- the console's gui_show, for the screenshots. */
  property string rowMenuShownFor: ""
  onRowMenuShownForChanged: rowMenuShownFor !== "" ? Qt.callLater( contacts_screen.openRowMenuOf, rowMenuShownFor ) : row_menu.close()
  // Closed, by a choice or by leaving: asked again, it opens again.
  Connections
  {
    target: row_menu
    function onOpenedChanged() { if( !row_menu.opened ) contacts_screen.rowMenuShownFor = "" }
  }
  /** The option set as the menu sets it -- the console's gui_show, for the screenshots. */
  property bool groupByCircleAsked: false
  onGroupByCircleAskedChanged: userCircleSections.groupByCircle = groupByCircleAsked

  // The Blocked list is the selection's other world: only there are the blocked selectable, Unblock the one action.
  Binding
  {
    target: userSelection
    property: "blockedList"
    value: userListPill.pill === 5 // UserListFilter.Blocked
  }

  // Leaving the tab ends the selection and closes a row's menu: no ticks wait unseen for a return, no menu over another screen.
  onVisibleChanged: if( !visible ) { userSelection.end(); row_menu.close(); searchBannerController.leaveUsersList() }

  // Esc ends the selection; an open search closes first, with its own Esc.
  Shortcut
  {
    sequence: "Esc"
    enabled: contacts_screen.selecting && contacts_screen.visible && !contacts_screen.searchShown
    onActivated: userSelection.end()
  }

  // Ctrl+A ticks the rows shown, as in every list of the computer; a focused text field keeps its own.
  Shortcut
  {
    sequences: [ StandardKey.SelectAll ]
    enabled: contacts_screen.selecting && contacts_screen.visible
    onActivated: userSelection.selectShown()
  }

  /** Opens the confirmation of action (UserSelectionAction) on the people ticked, naming them. */
  function confirmSelection( action )
  {
    const plan = userSelection.plan( action )
    selection_dialog.action = action
    selection_dialog.userIds = plan.userIds
    selection_dialog.names = plan.names
    selection_dialog.skipped = plan.skipped
    selection_dialog.open()
  }

  // The row menu's "Remove from list", as the person's page asks it.
  RemoveFromListDialog
  {
    id: remove_from_list_dialog
    objectName: "removeFromListDialog"

    property var userId

    anchors.centerIn: Overlay.overlay
    width: Math.min( ( Overlay.overlay ? Overlay.overlay.width : contacts_screen.width ) * 0.9, 320 )
    onRemoveConfirmed: appController.removeFromList( remove_from_list_dialog.userId, remove_from_list_dialog.name )
  }

  // The offer to turn Office off, asked first: what brings the offer up is what others send, which nobody proves, and
  // one tap would take the password and the circles away. The switch in Settings asks nothing: it is the person's own idea.
  ConfirmDialog
  {
    id: office_off_dialog
    objectName: "officeOffDialog"

    anchors.centerIn: Overlay.overlay
    width: Math.min( ( Overlay.overlay ? Overlay.overlay.width : contacts_screen.width ) * 0.9, 320 )
    heading: qsTr( "Turn Office off" )
    actions: ConfirmAction
    {
      text: qsTr( "Turn Office off" )
      destructive: true
      // What was asked, never acceptOffer(): the offer may have changed while the question was open.
      onTriggered: officeController.setEnabled( false )
    }

    PlainLabel
    {
      // availableWidth, not parent.width -- GroupDetailScreen.qml's leave_group_dialog says why.
      width: office_off_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "Without the network password and your circles, anyone on this network can find you and write to you. Turn it off only on a network you trust." )
    }
  }

  // Whom an action on the selection is done for, and whom it skips and why; done once confirmed.
  PeopleConfirmDialog
  {
    id: selection_dialog
    objectName: "selectionConfirmDialog"

    /** UserSelectionAction: 0 add to contacts, 1 remove from contacts, 2 unblock. */
    property int action: 0
    property var userIds: []

    anchors.centerIn: Overlay.overlay
    width: Math.min( ( Overlay.overlay ? Overlay.overlay.width : contacts_screen.width ) * 0.9, 360 )
    heading: selection_dialog.action === 0 ? qsTr( "Add %n person(s) to your contacts?", "", selection_dialog.userIds.length )
           : selection_dialog.action === 1 ? qsTr( "Remove %n person(s) from your contacts?", "", selection_dialog.userIds.length )
           : qsTr( "Unblock %n person(s)?", "", selection_dialog.userIds.length )
    //: A button: the verb.
    verb: selection_dialog.action === 0 ? qsTr( "Add" ) : selection_dialog.action === 1 ? qsTr( "Remove" ) : qsTr( "Unblock" )
    destructiveVerb: selection_dialog.action === 1
    consequence: selection_dialog.action === 1
                 //: In the confirmation of removing people from the contacts: what it changes for them.
                 ? qsTr( "They will no longer be able to call you, share their screen with you or invite you to a Mini App session." ) : ""
    onConfirmed: userSelection.apply( selection_dialog.action, selection_dialog.userIds )
    onClosed: contacts_screen.selectionConfirmShown = -1 // asked again, it opens again
  }

  // The selection ended some other way (Back, Esc, the tab left): its question goes with it.
  Connections
  {
    target: userSelection
    function onActiveChanged() { if( !userSelection.active ) selection_dialog.close() }
  }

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

  /** The user's details, or a group's: the tab's right column on a wide window, over the list otherwise. */
  function showDetails( user_id, is_group )
  {
    if( is_group )
      contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "GroupDetailScreen.qml" ), { groupId: user_id } )
    else
      contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "ContactDetailScreen.qml" ), { userId: user_id } )
  }

  // staged_urls (optional): files dropped on the contact, waiting in the chat's strip.
  function openChat( user_id, display_name, color_hex, avatar_version, staged_urls )
  {
    contacts_screen.StackView.view.openConversation( { chatId: user_id, chatTitle: display_name, chatColorHex: color_hex, chatAvatarVersion: avatar_version,
                                                       stagedUrls: staged_urls } )
  }

  /** Opens the row menu on the shown row named display_name, as a long press does; nothing when no row shows it. */
  function openRowMenuOf( display_name )
  {
    for( let index = 0; index < contacts_list_view.count; ++index )
    {
      const row = contacts_list_view.itemAtIndex( index )
      if( row && row.visible && row.Accessible.name === display_name )
      {
        row.contextMenuRequested( row.width / 2, row.height / 2 )
        return
      }
    }
  }

  // The rows' one context menu: whoever it was opened on.
  ContextMenu
  {
    id: row_menu
    property var user: ( {} )
    // "Select" only for whom this list may tick: a blocked person only in the Blocked list.
    // The copies only of what is known: an address while they are connected to us, a device's name when they told it.
    // "Remove from list" last, a person's only, never a blocked one's (the Blocked list keeps
    // them within Unblock's reach); muted with its reason while they are online.
    entries: [
      { action: "message", text: qsTr( "Send message" ), icon: "chat" },
      { action: "details", text: qsTr( "View details" ), icon: "info" }
    ].concat( row_menu.user.userId !== undefined && userSelection.isSelectable( row_menu.user.userId )
              ? [ { action: "select", text: qsTr( "Select" ), icon: "checklist" } ] : [] )
     .concat( [ { action: "copyName", text: qsTr( "Copy name" ), icon: "copy", startsGroup: true } ] )
     .concat( row_menu.user.ipAddress ? [ { action: "copyAddress", text: qsTr( "Copy IP address" ), icon: "copy" } ] : [] )
     //: The name of the computer, phone or tablet the person is on.
     .concat( row_menu.user.deviceName ? [ { action: "copyDevice", text: qsTr( "Copy device name" ), icon: "copy" } ] : [] )
     .concat( row_menu.user.userId !== undefined && !row_menu.user.isGroup && !row_menu.user.isBlocked
              ? [ { action: "remove", text: qsTr( "Remove %1 from list" ).arg( row_menu.user.displayName ), icon: "person-remove", destructive: true, startsGroup: true,
                    note: row_menu.user.isOnline ? qsTr( "You can remove %1 when they are offline" ).arg( row_menu.user.displayName ) : "" } ] : [] )
    onTriggered: function( action )
    {
      if( action === "remove" )
      {
        if( !row_menu.user.isOnline )
        {
          remove_from_list_dialog.userId = row_menu.user.userId
          remove_from_list_dialog.name = row_menu.user.displayName
          remove_from_list_dialog.open()
        }
      }
      else if( action === "select" )
        userSelection.start( row_menu.user.userId )
      else if( action === "copyName" )
        clipboardController.setText( row_menu.user.displayName ) // copies: a person's menu, "Copy name"
      else if( action === "copyAddress" )
        clipboardController.setText( row_menu.user.ipAddress ) // copies: a person's menu, "Copy IP address"
      else if( action === "copyDevice" )
        clipboardController.setText( row_menu.user.deviceName ) // copies: a person's menu, "Copy device name"
      else if( action === "message" )
        contacts_screen.openChat( row_menu.user.userId, row_menu.user.displayName, row_menu.user.colorHex, row_menu.user.avatarVersion )
      else if( action === "details" )
        contacts_screen.showDetails( row_menu.user.userId, row_menu.user.isGroup )
    }
  }

  // Opens the list's search (ListSearchHeader.qml): the magnifier, typing, Ctrl+F through Shell.showSearch().
  function revealSearch( first_text )
  {
    if( users_pinned_search.visible )
      users_pinned_search.reveal( first_text )
    else if( contacts_list_view.headerItem )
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

  // A phone's keyboard open over a low list, its search open: the title and the pills go, the field and what it finds stay.
  LowRoom
  {
    id: low_room
    objectName: "lowRoom"
    height: contacts_screen.height - page_edges.SafeArea.margins.top
    needed: users_header.naturalTitleHeight - users_header.SafeArea.margins.top + users_header.contentHeightBelow + 56 + theme.avatarListSize + 20 // the field and one row
  }
  Item { id: page_edges; anchors.fill: parent } // its safe area is the page's, which the header's own margin is not once moved
  readonly property bool searchAlone: low_room.stage > 0 && !!contacts_list_view.headerItem && contacts_list_view.headerItem.shown && !contacts_screen.selecting

  ColumnLayout
  {
    anchors.fill: parent
    anchors.topMargin: contacts_screen.searchAlone ? page_edges.SafeArea.margins.top : 0
    spacing: 0

    ScreenHeader
    {
      id: users_header
      visible: !contacts_screen.searchAlone
      Layout.fillWidth: true
      // Selecting, the title line is the selection's bar: Cancel, the count, Select all, the actions.
      title: contacts_screen.selecting ? qsTr( "%n selected", "", userSelection.count ) : qsTr( "Users" )
      alignedTitleHeight: contacts_screen.StackView.view ? contacts_screen.StackView.view.detailHeaderHeight : 0

      leadingShown: contacts_screen.selecting
      leading: IconButton
      {
        objectName: "cancelSelectionButton"
        name: "close"
        text: qsTr( "Cancel selection" )
        onClicked: userSelection.end()
      }

      actions: [
        // On a computer only, while the list is longer than the window and its search is closed (ListSearchHeader.qml).
        IconButton
        {
          objectName: "usersSearchButton"
          visible: !contacts_screen.selecting && !formFactor.isTouch && !users_pinned_search.pinned && !contacts_screen.newcomer && !!contacts_list_view.headerItem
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
          visible: !contacts_screen.selecting
          name: "refresh"
          text: qsTr( "Refresh users" )
          enabled: !appController.isSearching && contacts_screen.searchWayOn
          Accessible.description: appController.isSearching ? qsTr( "A search is running" )
                                  : !contacts_screen.searchWayOn ? qsTr( "Every way to search is off" ) : ""
          onClicked: appController.searchUsersAgain()
        },
        IconButton
        {
          visible: !contacts_screen.selecting
          name: "person-add"
          text: qsTr( "Add users" )
          onClicked: contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "SearchUsersScreen.qml" ) )
        },
        // The bar's last icon: "Select users", then the list's order (online, favorites, name -- or by name alone)
        // and the circles' grouping, kept across starts.
        IconButton
        {
          id: sort_button
          objectName: "usersMoreButton"
          visible: !contacts_screen.selecting
          name: "more"
          text: qsTr( "More options" )
          onClicked: sort_menu.open()

          ThemedMenu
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

            // Starts an empty selection; a row's own menu starts it with that row.
            MenuItem
            {
              objectName: "selectUsersItem"
              text: qsTr( "Select users" )
              // The row menu's Select icon; the order's entries carry none, only their mark.
              icon.source: "image://icon/" + IconSource.nameFor( "checklist", theme.platform ) + "/" + encodeURIComponent( MenuInk.of( this ).toString() )
              icon.color: "transparent"
              enabled: contacts_list_view.count > 0
              onTriggered: userSelection.start()
            }
            MenuSeparator {}
            // The order: one of two, radio items of one group.
            ButtonGroup { id: sort_order_group }
            RadioMenuItem
            {
              text: qsTr( "Online first" )
              ButtonGroup.group: sort_order_group
              checked: !userListSorting.byName
              onTriggered: userListSorting.byName = false
            }
            RadioMenuItem
            {
              text: qsTr( "By name" )
              ButtonGroup.group: sort_order_group
              checked: userListSorting.byName
              onTriggered: userListSorting.byName = true
            }
            MenuItem
            {
              objectName: "groupsFirstItem"
              text: qsTr( "Groups first" )
              checkable: true
              checked: userListSorting.groupsFirst
              onTriggered: userListSorting.groupsFirst = checked
            }
            MenuItem
            {
              objectName: "compactListItem"
              //: A tick in the Users list's menu: each person on one line, so that more people fit on the screen.
              text: qsTr( "Compact list" )
              checkable: true
              checked: userListLayout.compact
              onTriggered: userListLayout.compact = checked
            }
            MenuItem
            {
              objectName: "deviceNamesItem"
              //: A tick in the Users list's menu: the name of the computer, phone or tablet each person is on, beside their state.
              text: qsTr( "Show device names" )
              checkable: true
              checked: userListLayout.deviceNames
              onTriggered: userListLayout.deviceNames = checked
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
              text: qsTr( "Group users by circle" )
              checkable: true
              checked: userCircleSections.groupByCircle
              onTriggered: userCircleSections.groupByCircle = checked
            }
          }
        },
        // The selection's actions, each for whom it applies: disabled, with why, when it applies to none ticked.
        IconButton
        {
          objectName: "selectAllButton"
          visible: contacts_screen.selecting
          name: "select-all"
          text: qsTr( "Select all" )
          onClicked: userSelection.selectShown()
        },
        IconButton
        {
          objectName: "addToContactsButton"
          visible: contacts_screen.selecting && !userSelection.blockedList
          enabled: { userSelection.revision; return userSelection.applicableCount( 0 ) > 0 }
          name: "person-add"
          text: qsTr( "Add to contacts" )
          Accessible.description: { userSelection.revision; return userSelection.disabledReason( 0 ) }
          onClicked: contacts_screen.confirmSelection( 0 )
        },
        IconButton
        {
          objectName: "removeFromContactsButton"
          visible: contacts_screen.selecting && !userSelection.blockedList
          enabled: { userSelection.revision; return userSelection.applicableCount( 1 ) > 0 }
          name: "person-remove"
          text: qsTr( "Remove from contacts" )
          Accessible.description: { userSelection.revision; return userSelection.disabledReason( 1 ) }
          onClicked: contacts_screen.confirmSelection( 1 )
        },
        IconButton
        {
          objectName: "unblockButton"
          visible: contacts_screen.selecting && userSelection.blockedList
          enabled: userSelection.count > 0
          name: "block"
          text: qsTr( "Unblock" )
          onClicked: contacts_screen.confirmSelection( 2 )
        }
      ]

      // The search always in sight, over the pills: out of the list, which scrolls under it.
      PinnedSearchField
      {
        id: users_pinned_search
        objectName: "usersPinnedSearch"
        Layout.fillWidth: true
        visible: pinned && !contacts_screen.newcomer
        list: contacts_list_view
        //: The verb: a button, or the hint of a search field.
        placeholderText: qsTr( "Search" )
        onTextChanged: if( pinned || text.length === 0 ) userListFilterModel.filterPrefix = text
      }

      FilterPills
      {
        id: user_pills
        objectName: "usersFilterPills"
        visible: !contacts_screen.newcomer
        // In UserListFilter's order: it applies the pill and keeps it for the next start.
        labels: [ qsTr( "All" ), qsTr( "Contacts" ), qsTr( "Online" ), qsTr( "Favorites" ), qsTr( "Groups" ), qsTr( "Blocked" ) ]
        currentIndex: userListPill.pill
        onCurrentIndexChanged: userListPill.pill = currentIndex
      }
    }

    // While Office is off, always, so that nobody wonders why the network
    // password and the circles no longer hold: nothing turns it on again by
    // itself. The briefcase is Office's mark; the words say it all.
    RowLayout
    {
      objectName: "officeOffLine"
      visible: !officeController.enabled && !contacts_screen.searchAlone
      Layout.fillWidth: true
      Layout.leftMargin: 14
      Layout.rightMargin: 14
      Layout.topMargin: 6
      Layout.bottomMargin: 6
      spacing: 8

      Icon
      {
        Layout.alignment: Qt.AlignTop
        name: "briefcase"
        size: 16
        color: theme.textSecondaryColor
        Accessible.ignored: true
      }

      PlainLabel
      {
        objectName: "officeOffText"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        text: qsTr( "Office is off: you meet everyone, without the network password or circles." )
      }
    }

    // What BeeBEEP's search is doing, or how it ended (SearchBanner.qml).
    // What makes a user think BeeBEEP is not working is an empty list, or
    // one that has stopped, not an incomplete one. To someone who has met
    // nobody yet the first-contact explanation already says that it looks
    // and, at the end, what was learned and the ways on: there only the
    // measure is added, while a search somebody asked for runs.
    SearchBanner
    {
      id: status_line
      objectName: "searchBanner"

      readonly property bool explained: contacts_screen.newcomer && !contacts_screen.besideDetail

      Layout.fillWidth: true
      phase: contacts_screen.searchAlone ? "" : searchBannerController.phase === "searching" ? "searching"
        : searchBannerController.phase === "finished" ? ( contacts_screen.newcomer ? "" : "finished" )
        : appController.searchingForPeers && !explained ? "moving" : ""
      permille: searchBannerController.permille
      secondsLeft: searchBannerController.secondsLeft
      addressesAsked: searchBannerController.addressesAsked
      foundCount: searchBannerController.foundUsers.length
      canSearchFarther: searchBannerController.canSearchFarther
      onlineCount: userListModel.onlineCount
      onStopRequested: searchBannerController.stop()
      onCloseRequested: searchBannerController.close()
      onSearchFartherRequested: searchBannerController.searchFarther()
      onAddUserRequested: contacts_screen.StackView.view.showDetail( Qt.resolvedUrl( "SearchUsersScreen.qml" ) )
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
      visible: !contacts_screen.searchAlone && !contacts_screen.newcomer && userListModel.onlineCount === 0 && !status_line.visible && officeController.offer.length === 0
      //: The Users list's notice when nobody is online but some contacts are heard nearby over Bluetooth: a message to them can still go.
      text: userListModel.nearbyCount > 0 ? qsTr( "Nobody online. %n reachable.", "", userListModel.nearbyCount )
                                          : qsTr( "Nobody on your list is online right now." )
    }

    // **Asked at the moment of need, never as a banner**: nobody online and
    // Office, by the evidence heard, hiding people around (another network
    // password, peers out of sight) or, off, keeping them away (our own
    // password heard, a peer closing us). One question, no names, no count,
    // nothing switched by itself; none while the administrator locks
    // Office (officeController.offer is then empty). It takes the place of
    // the line above, and shows a newcomer too: that is when it matters.
    NoticeBar
    {
      objectName: "officeOfferBar"
      visible: !contacts_screen.searchAlone && officeController.offer.length > 0 && userListModel.onlineCount === 0 && !status_line.visible
      text: officeController.offer === "off"
            ? qsTr( "Nobody here? Office may be hiding people around you: another network password, or other circles." )
            : qsTr( "Nobody here? People around you use Office: your network password or your circles." )

      ActionButton
      {
        objectName: "officeOfferButton"
        text: officeController.offer === "off" ? qsTr( "Turn Office off" )
              : officeController.offer === "on" ? qsTr( "Turn Office on" )
              : qsTr( "Use circles again" )
        onClicked: officeController.offer === "off" ? office_off_dialog.open() : officeController.acceptOffer()
      }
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
      activeFocusOnTab: true // in by Tab at the current row; from there the arrows
      // On a computer in sight while the list overflows, a phone's with the finger (PageScrollBar.qml).
      ScrollBar.vertical: PageScrollBar { objectName: "usersScrollBar"; flickable: contacts_list_view }

      // The search field, above the first row, only when the list needs it (ListSearchHeader.qml).
      header: ListSearchHeader
      {
        list: contacts_list_view
        replaced: users_pinned_search.pinned
        //: The verb: a button, or the hint of a search field.
        placeholderText: qsTr( "Search" )
        onTextChanged: userListFilterModel.filterPrefix = text
      }

      // Typing while the list has focus opens the search with that first character.
      Keys.onPressed: function( event )
      {
        ListKeyboard.showRowReached( contacts_list_view, event )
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
        isCircle: Number( section ) >= userCircleSections.firstCircleSection
                  && Number( section ) < userCircleSections.firstCircleSection + userCircleSections.circleSectionCount
        // Read again as rows come and go: a search, a pill, someone arriving.
        count: { contacts_list_view.count; return userListFilterModel.countOf( "circleSection", section ) }
        folded: contacts_screen.isFolded( section )
        onClicked: contacts_screen.toggleFolded( section )
      }

      delegate: ContactDelegate
      {
        id: contact_row
        compact: userListLayout.compact
        // Found by the device's name, the row shows it whatever the menu's tick says: otherwise nothing in it would say why it is here.
        showsDevice: userListLayout.deviceNames
                     || ( userListFilterModel.filterPrefix.length > 0 && userListFilterModel.matches( model.deviceName || "" ) )
        found: !model.isGroup && searchBannerController.justFoundUsers.includes( model.userId )
        // A folded section's rows take no room and no focus.
        visible: !contacts_screen.isFolded( model.circleSection )
        height: visible ? implicitHeight : 0
        selecting: contacts_screen.selecting
        selected: { userSelection.revision; return userSelection.contains( model.userId ) }
        // A group is never ticked: its checkbox shows, disabled.
        selectable: !model.isGroup && model.isBlocked === userSelection.blockedList
        // The chat opens in the Chats tab, whichever width (Shell.openConversation()); selecting, or with Ctrl or
        // Shift held on a computer, the click is the selection's.
        onClicked:
        {
          if( userSelection.click( model.userId ) )
            return
          const by_pointer = contact_row.clickedByPointer()
          contacts_screen.openChat( model.userId, model.displayName, model.colorHex, model.avatarVersion )
          if( by_pointer )
            contacts_screen.StackView.view.guardDoubleClick( contact_row.pointerPressPoint )
        }
        onDetailsRequested: contacts_screen.showDetails( model.userId, model.isGroup )
        onFilesDropped: ( urls ) => contacts_screen.openChat( model.userId, model.displayName, model.colorHex, model.avatarVersion, urls )
        // Selecting, a long press or a right click ticks too: no menu over a selection.
        onContextMenuRequested: function( x, y )
        {
          if( contacts_screen.selecting )
          {
            userSelection.toggle( model.userId )
            return
          }
          row_menu.user = { userId: model.userId, displayName: model.displayName, colorHex: model.colorHex, avatarVersion: model.avatarVersion,
                            isGroup: model.isGroup, isBlocked: !!model.isBlocked, isOnline: !!model.isReachable,
                            deviceName: model.deviceName || "", ipAddress: model.isGroup ? "" : userListModel.userAsMap( model.userId ).ipAddress || "" }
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
        text: qsTr( "No name matches \"%1\"." ).arg( userListFilterModel.filterPrefix )
        color: theme.textSecondaryColor
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        width: parent.width * 0.8
      }
    }
  }
}
