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
import "components"
import "components/IconSource.js" as IconSource
import "screens"

// Always-present navigation chrome, hosted by Main.qml. Mobile-first: one
// TabPane per tab (components/TabPane.qml), each with its own stacks kept
// for the run, navigated via a TabBar docked at the bottom on a narrow
// window; with two columns, or on a window wider than high (see usesRail),
// the same tabs move to a side rail instead. A tab chosen shows its pane as
// it was left. Individual screens never manage their own top-level
// navigation. Also owns
// the app-wide feedback: the states on top (Offline and the others, see the
// TopBanner column below) and a transient snackbar for events, relaying
// appController.notificationReceived() -- both belong here, not in an
// individual screen, since they must stay visible regardless of which tab
// is showing.
Item
{
  id: shell

  // Two columns: never on a phone, upright or turned (a phone keeps the
  // layout the person is used to); on a tablet and a computer once the window
  // is wideBreakpoint wide, by its width alone -- a 500x400 window is one
  // column. FormFactor holds the rule; DatePicker.qml reads the same one.
  readonly property bool isWide: !formFactor.isPhone && width >= formFactor.wideBreakpoint
  /** A phone or a tablet, by its system: "this device" where a computer says "this computer". */
  readonly property bool onPhoneOrTablet: Qt.platform.os === "android" || Qt.platform.os === "ios"
  // The tabs on a side rail in place of the bottom TabBar: with two
  // columns, and on any window wider than high: a turned phone is short
  // on height, which the bottom bar costs and the rail does not. width
  // == height stays at the bottom.
  readonly property bool usesRail: isWide || width > height
  // A page open over a tab's list has the whole window, no bottom bar under
  // it, as WhatsApp's and Telegram's on iPhone and Android: a chat, a game,
  // a contact's details. Its header has Back -- a chat's and a mini app's
  // with the unread count, the bar's badge gone -- and a chat's composer
  // takes the bar's place.
  // Every tab with a list and what it opens (Chats, Users, Apps, a
  // computer's Settings); the rail and two columns are untouched.
  // **Deliberately on every one-column window**, a computer's narrow one
  // too: one layout behaves one way wherever it runs.
  readonly property bool pageCoversTabs:
  {
    const loader = panes.count > 0 ? panes.itemAt( tab_bar.currentIndex ) : null
    return loader !== null && loader.item !== null && loader.item.listCovered === true
  }
  // The height of the composer of the chat that took the tabs' place, the
  // safe area under it included; 0 with no such chat or a page over it.
  readonly property real chatComposerClearance:
  {
    if( !shell.pageCoversTabs || tab_bar.currentIndex !== shell.chatsTabIndex )
      return 0
    const loader = panes.itemAt( shell.chatsTabIndex )
    const top = loader && loader.item ? loader.item.detail.currentItem : null
    return top && top.composerClearance !== undefined ? top.composerClearance : 0
  }
  // The widest text and cards grow on a wide window, one number for the
  // window: every tab's pages (TabPane.readableWidth, unless the tab names
  // a narrower one) and the new network's bar on top.
  readonly property real readableWidth: 720

  // The tabs are found by their key, not by a position the list may change
  // (screens, below: a phone has no Settings tab).
  readonly property int chatsTabIndex: shell.tabIndex( "chats" )
  readonly property int usersTabIndex: shell.tabIndex( "users" )
  readonly property int appsTabIndex: shell.tabIndex( "apps" )
  /** -1 on a phone, where Settings is inside You. */
  readonly property int settingsTabIndex: shell.tabIndex( "settings" )
  readonly property int youTabIndex: shell.tabIndex( "you" )
  /** Settings' sections are You's own rows (a phone), not a tab of their own. */
  readonly property bool settingsInsideYou: shell.settingsTabIndex < 0

  /** The index in screens of the tab with key; -1 for none. */
  // The words of the notice of a style refused at load, still to come:
  // worded and translated before its code. **Deliberately never called until
  // then**: a function, not a property, so no instance holds the list.
  function styleNoticeWords()
  {
    return [
      //: The bar on top, once, drawn in BeeBEEP's own colors: a style turned on could no longer be used. %1 the style's name.
      QT_TR_NOOP( "%1 can no longer be used: some of its text would be hard to read. BeeBEEP's own colors are back." ),
      //: The notice's button: opens the list of installed styles.
      QT_TR_NOOP( "Choose" ),
      //: The name a screen reader says for Choose.
      QT_TR_NOOP( "Choose another style" ),
      //: The notice's other button.
      QT_TR_NOOP( "Close" )
    ]
  }

  function tabIndex( key ) { return shell.screens.findIndex( tab => tab.key === key ) }

  readonly property CatalogueScope catalogueScope: CatalogueScope {}

  // A tab's badge, one place for the bottom bar and the side rail: Chats the messages waiting, Users the people online, Apps the Mini Apps to update.
  function tabBadgeCount( index )
  {
    if( index === shell.chatsTabIndex )
      return chatListModel.listUnreadCount
    if( index === shell.appsTabIndex )
      return shell.catalogueScope.updateCount
    return index === shell.usersTabIndex ? userListModel.onlineCount : 0
  }

  function tabBadgeCountPhrase( index )
  {
    if( index === shell.chatsTabIndex )
      //: The Chats tab's badge, for a screen reader: how many messages wait unread.
      return qsTr( "%n unread", "", chatListModel.listUnreadCount )
    if( index === shell.usersTabIndex )
      //: The Users tab's badge, for a screen reader: how many people are online now.
      return qsTr( "%n online", "", userListModel.onlineCount )
    if( index === shell.appsTabIndex )
      //: The Apps tab's badge, for a screen reader: how many Mini Apps installed here have a newer version.
      return qsTr( "%n Mini App(s) to update", "", shell.catalogueScope.updateCount )
    return ""
  }

  function tabBadgeColor( index ) { return index === shell.usersTabIndex ? theme.onlineStatusColor : theme.unreadBadgeColor }
  function tabBadgeTextColor( index ) { return index === shell.usersTabIndex ? theme.textOnOnlineBadgeColor : theme.textOnUnreadBadgeColor }

  // A peer's file or link that asks first: in the window it was pressed in.
  Connections
  {
    target: typeof attachmentOpener !== "undefined" ? attachmentOpener : null
    function onConfirmationNeeded( kind, target, details ) { shell.frontNotices().askBeforeOpening( kind, target, details ) }
  }

  /** The TabPane of the tab at index, made on first use and kept for the run; null for no such tab. */
  function pane( index )
  {
    const loader = panes.itemAt( index )
    if( !loader )
      return null
    loader.active = true // a Loader loads synchronously: the pane is there on return
    return loader.item
  }

  /** The pane of the tab shown. */
  function currentPane() { return shell.pane( tab_bar.currentIndex ) }
  /** Whether the crash report's own page is in front in the current tab: the crash notice there would only repeat it. */
  function crashReportInFront()
  {
    const pane = shell.currentPane()
    if( !pane )
      return false
    const stack = pane.split ? pane.detail : pane.master
    return !!stack && !!stack.currentItem && stack.currentItem.objectName === "crashReportScreen"
  }

  /** Whether the window's keyboard focus is on item or inside it. */
  function holdsFocus( item )
  {
    for( let focused = shell.Window.activeFocusItem; focused; focused = focused.parent )
    {
      if( focused === item )
        return true
    }
    return false
  }

  /**
   * A row's click by the mouse or a finger in tab from_tab, its press at scene_point, once it asked for what it opens.
   * When that took the person to another tab, for the system's double-click time a press within its double-click distance
   * of scene_point is the second half of a double click begun on the row, and is kept from what the new tab shows under
   * it. A double click on a Users row opened its chat in 5.x, and people keep the habit. Nothing when the click left the
   * tab as it was: a second click there meets the row it was meant for.
   *
   * **Deliberately timed from now, not from the press**: opening a chat can take longer than the double-click time, and
   * the second press, waiting meanwhile, still comes after it.
   */
  function guardDoubleClick( scene_point, from_tab )
  {
    if( tab_bar.currentIndex === from_tab )
      return
    double_click_guard.from = shell.mapFromItem( null, scene_point.x, scene_point.y )
    double_click_guard_time.restart()
  }

  // Every "open this chat" in the app comes through here (ChatsScreen.qml's
  // and ContactsScreen.qml's rows, a notification click): the chat opens in
  // the Chats tab's right column -- beside the list on a wide window, over it
  // on a narrow one -- whichever tab asked, so one conversation exists at
  // a time and no screen needs to know which layout is in effect.
  //
  // A chat in a window of its own is brought forward there instead, whoever
  // asked, and this window stays as it is: one chat in one place. One that
  // opens apart (ChatWindows.opensApart()) gets its window now.
  //
  // The chat already open there (a notification's click on it) stays as it
  // is, with whatever is over it -- an Invite half written, a group's detail.
  // props.stagedUrls (optional): files dropped on a chat's row or a contact, put in the chat's strip once it is open --
  // never a property of the screen, which stages them as its own drop (ConversationScreen.stageFiles()).
  //
  // The tab shown when it opened, unless Chats, is where its Back goes (rememberChatOrigin()). props.noOrigin: none,
  // for the console's open; a chat coming back from its own window (props.composer) has none either.
  function openConversation( props )
  {
    const from_tab = tab_bar.currentIndex
    const staged_urls = props.stagedUrls
    const screen_props = Object.assign( {}, props )
    delete screen_props.stagedUrls
    delete screen_props.noOrigin
    const out = chatWindows !== null ? chatWindows.bringForward( props.chatId ) : null
    if( out )
    {
      if( staged_urls && staged_urls.length > 0 )
        out.stageFiles( staged_urls )
      return out
    }
    const chats = shell.pane( shell.chatsTabIndex )
    const here = chats.detail.get( 0 )
    // A composer comes with a chat just attached: the one time a chat that opens apart comes here.
    if( chatWindows !== null && !props.composer && !( here && here.objectName === "conversationScreen" && here.chatId === props.chatId ) )
    {
      if( chatWindows.opensApart( props.chatId ) && chatWindows.detach( screen_props, shell.columnOnScreen( chats.detail ) ) )
        return shell.openConversation( props ) // out now: forward, with its files
      if( chatWindows.isKeptByTheLimit( props.chatId ) )
        shell.sayNoMoreWindows()
    }
    shell.showTab( shell.chatsTabIndex )
    let chat = chats.detail.get( 0 )
    if( !chat || chat.objectName !== "conversationScreen" || chat.chatId !== props.chatId )
      chat = chats.openInDetail( Qt.resolvedUrl( "screens/ConversationScreen.qml" ), screen_props )
    if( chat && staged_urls && staged_urls.length > 0 )
      chat.stageFiles( staged_urls )
    if( chat )
      shell.rememberChatOrigin( props.noOrigin || props.composer ? shell.chatsTabIndex : from_tab, props.chatId )
    return chat
  }

  /**
   * Back from a chat goes where the person was when it opened, as Telegram's does: the tab shown then, as it was left
   * (a tab's screens are never unloaded: its scroll, its search, a page over it stay). Chats itself has no origin: its
   * list is where Back goes anyway. Forgotten at any change of tab -- a tab picked, Back itself -- and when another
   * chat opens; it belongs to the chat at the Chats column's root, and to no other.
   */
  property int chatOriginTab: -1
  property var chatOriginChatId: undefined

  function rememberChatOrigin( tab, chat_id )
  {
    shell.chatOriginTab = tab === shell.chatsTabIndex ? -1 : tab
    shell.chatOriginChatId = shell.chatOriginTab < 0 ? undefined : chat_id
  }

  /** The chat on top of Chats' column, at its root, opened from another tab: its Back goes to that tab. */
  readonly property bool chatBackGoesToOrigin:
  {
    if( shell.chatOriginTab < 0 || panes.count === 0 )
      return false
    const loader = panes.itemAt( shell.chatsTabIndex )
    const chats = loader ? loader.item : null
    const top = chats ? chats.detail.currentItem : null
    return chats !== null && chats.detail.depth === 1 && top !== null && top.objectName === "conversationScreen" && top.chatId === shell.chatOriginChatId
  }

  /** Back from that chat: to the tab it was opened from; on a narrow window the column closes first, as its Back does. */
  function backToChatOrigin()
  {
    const tab = shell.chatOriginTab
    const chats = shell.pane( shell.chatsTabIndex )
    if( !chats.wide )
      chats.closeDetail()
    shell.showTab( tab )
  }

  /** Back at the root of a tab's right column (its chat's arrow, Esc): the chat's origin when it has one, else the column closes. */
  function backFromColumnRoot( pane, index )
  {
    if( index === shell.chatsTabIndex && shell.chatBackGoesToOrigin )
      shell.backToChatOrigin()
    else
      pane.closeDetail()
  }

  /**
   * A new message has just shown the window ("Bring BeeBEEP to the front"): it opens on that chat, as the person finds it when they come.
   *
   * **Never over something the person was doing here**: a text not sent, an edit, files waiting, a voice note being
   * recorded, a dialog, a page open in the chats' column (a group half made, a contact's page). Then everything stays
   * as it is and the list's count says the rest. The message is not marked as read: the window is not the active one.
   */
  function showMessagedChat( chat_id )
  {
    const chat = chatListModel.chatAsMap( chat_id )
    if( Object.keys( chat ).length === 0 )
      return // no row for it
    if( chatWindows !== null && ( chatWindows.openChats.includes( chat.chatId ) || chatWindows.opensApart( chat.chatId ) ) )
      return // its own window came up; or it has none yet, and none opens by itself
    // What is open over the window is an item of the Overlay while it shows: a dialog, a menu. The snackbar is nobody's work.
    const snackbar = window_notices.popup.contentItem.parent
    if( shell.Overlay.overlay.visibleChildren.some( item => item !== snackbar ) )
      return
    const detail = shell.pane( shell.chatsTabIndex ).detail
    const open_chat = detail.get( 0 )
    if( detail.depth > 1 || ( open_chat && ( open_chat.objectName !== "conversationScreen" || ( open_chat.chatId !== chat.chatId && open_chat.holdsUnsentWork ) ) ) )
      return
    shell.openConversation( { chatId: chat.chatId, chatTitle: chat.title,
      chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion } )
  }

  // A chat leaves this window for one of its own (ChatWindows): its header's
  // icon, with the conversation that asks; the list's menu, by its id. The
  // column empties at once and the window opens over it, what the composer
  // holds carried along.
  function moveToOwnWindow( conversation )
  {
    if( chatWindows.full )
    {
      shell.sayNoMoreWindows()
      return
    }
    const detail = shell.pane( shell.chatsTabIndex ).detail
    const column = shell.columnOnScreen( detail )
    const props = conversation.handOver()
    detail.clear( StackView.Immediate )
    if( !chatWindows.detach( props, column ) )
      shell.openConversation( props ) // no window could be made: the chat stays here, nothing lost
  }

  function openInOwnWindow( chat_id )
  {
    if( chatWindows === null || !chatWindows.enabled )
      return
    const chats = shell.pane( shell.chatsTabIndex )
    const open_chat = chats.detail.depth > 0 ? chats.detail.get( 0 ) : null
    if( open_chat && open_chat.objectName === "conversationScreen" && open_chat.chatId === chat_id )
    {
      // Something is open over it, maybe half written (a poll, an invitation): the chat comes forward where it is.
      if( chats.detail.depth > 1 )
        shell.showTab( shell.chatsTabIndex )
      else
        open_chat.changePlace()
      return
    }
    const chat = chatListModel.chatAsMap( chat_id )
    if( Object.keys( chat ).length === 0 )
      return
    if( chatWindows.full )
    {
      shell.sayNoMoreWindows()
      return
    }
    chatWindows.detach( { chatId: chat.chatId, chatTitle: chat.title, chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion },
                        shell.columnOnScreen( chats.detail ) )
  }

  function columnOnScreen( column )
  {
    const corner = column.mapToGlobal( 0, 0 )
    return Qt.rect( corner.x, corner.y, column.width, column.height )
  }

  function sayNoMoreWindows()
  {
    shell.showSnackbar( qsTr( "Too many chats are in their own window: close one first." ), 5000 )
  }

  // What a chat's own window asks of this one; null where a chat has none (a phone, a tablet).
  Connections
  {
    target: chatWindows
    function onActiveChanged()
    {
      if( chatWindows.activeChat )
        shell.frontChat = chatWindows.activeChat
    }
    function onNoticesLeft( held ) { window_notices.takeOver( held ) }
    function onAttachRequested( conversation ) { shell.openConversation( conversation ) }
    function onConversationRequested( conversation )
    {
      if( !chatWindows.openChats.includes( conversation.chatId ) && !chatWindows.opensApart( conversation.chatId ) )
        chatWindows.mainWindowRequested()
      shell.openConversation( conversation )
    }
    function onSettingsSectionRequested( source, name )
    {
      chatWindows.mainWindowRequested()
      shell.showSettingsPage( source, name, "", "" )
    }
  }

  // A tab chosen from outside the tabs (a menu bar command, AppActionRouter.qml
  // below): shown as it was left, like a tab tapped.
  function showTab( index )
  {
    shell.startTabSettled = true // chosen: a start's own choice comes too late
    tab_bar.currentIndex = index
  }

  // The tab a cold start opens on: Users while there is nobody to write
  // to, Chats otherwise (appController.startTab, SmartStartTab), known
  // once the saved data has landed -- under the splash. Applied once, and
  // never after anything else showed a tab (a notification's chat, a tap,
  // the console): a tab never changes under the person's finger.
  property bool startTabSettled: false

  function applyStartTab()
  {
    if( shell.startTabSettled || appController.startTab === "" )
      return
    shell.startTabSettled = true
    const index = shell.tabIndex( appController.startTab )
    if( index >= 0 )
      tab_bar.currentIndex = index
  }

  // A tab tapped (the TabBar, the rail): another tab is shown as it was left;
  // the tab already shown goes back to its list (TabPane.goToRoot()), as
  // WhatsApp and iOS do. was_current is read when the press starts, before
  // the TabBar moves its own currentIndex.
  // Chats with unread messages also leads to them (ChatsScreen's
  // showNextUnread()): from another tab the first unread chat is brought
  // into view, **never opened** -- opening marks it as read, and the person
  // only came to look. Chosen again on a computer with the list in sight,
  // the next one opens; on a phone or a tablet, and wherever the tap first
  // had a page to close, that comes first and a row is only brought into view.
  // With the Archive or BEEP open from its icon in the side bar, Chats leaves
  // it: the bar's one marker comes back to the icon just chosen. The person
  // comes from another icon, so nothing is opened, as from another tab.
  function chooseTab( index, was_current )
  {
    const leaves_aside = index === shell.chatsTabIndex && shell.asideIn( shell.pane( index ) ).length > 0
    if( leaves_aside )
      shell.pane( index ).closeDetail()
    const chats_list = index === shell.chatsTabIndex ? shell.pane( index ).master.get( 0 ) : null
    if( was_current && !leaves_aside )
    {
      const pane = shell.pane( index )
      const had_pages = pane.detailCovers || pane.master.depth > 1 || ( formFactor.isTouch && pane.detail.depth > 1 )
      pane.goToRoot()
      if( chats_list && !( formFactor.isTouch && had_pages )
          && chats_list.showNextUnread( !formFactor.isTouch && !had_pages, false ) && !formFactor.isTouch && !had_pages )
        return // in the chat just opened, the keyboard too
      // On a computer the click left the keyboard on the tab, and the arrows did nothing in the list.
      if( Qt.platform.os !== "android" && Qt.platform.os !== "ios" )
        shell.pane( index ).giveFocusBack()
    }
    else
    {
      shell.showTab( index )
      if( chats_list )
        chats_list.showNextUnread( false, true )
      if( leaves_aside ) // a computer's only: what had the keyboard is gone
        shell.pane( index ).giveFocusBack()
    }
  }

  // The Archive and BEEP, each with an icon under Users in a computer's side
  // bar or with its row on top of the Chats list, never both. sideBar holds
  // the person's two wishes and what is shown now, which the list reads too.
  readonly property bool hasArchive: chatListModel.archivedChatCount > 0 || chatArchiveListModel.count > 0
  readonly property bool archiveHasPlace: shell.usesRail && !formFactor.isTouch && sideBar.archiveWanted && shell.hasArchive
  readonly property bool beepHasPlace: shell.usesRail && !formFactor.isTouch && sideBar.beepWanted && chatListModel.hasDefaultChat
  readonly property int asideCount: ( shell.archiveHasPlace ? 1 : 0 ) + ( shell.beepHasPlace ? 1 : 0 )
  readonly property real railHeight: shell.height - shell_safe_area.SafeArea.margins.top - shell_safe_area.SafeArea.margins.bottom
  readonly property bool railShowsBee: sideBar.hasRoomForBee( shell.railHeight, theme.touchTargetSize, shell.screens.length, shell.asideCount )
  readonly property bool asidesFit: sideBar.hasRoomForIcons( shell.railHeight, theme.touchTargetSize, shell.screens.length, shell.asideCount )
  /** "archive", "beep", both or neither: one value, so that the two change together. */
  readonly property string asides: !shell.asidesFit ? "" : ( shell.archiveHasPlace ? "archive " : "" ) + ( shell.beepHasPlace ? "beep" : "" )
  onAsidesChanged: shell.placeAsides()

  // **The keyboard's place first, then the move**: an item that goes takes the focus with it, and nothing else asks for it.
  function placeAsides()
  {
    const archive = shell.asides.includes( "archive" )
    const beep = shell.asides.includes( "beep" )
    const chats = panes.count > 0 ? shell.pane( shell.chatsTabIndex ) : null
    const chats_list = chats ? chats.master.get( 0 ) : null
    if( archive && chats_list )
      chats_list.leaveArchiveRow()
    const window = shell.Window.window
    const icon_goes = ( !archive && rail_archive_tab.activeFocus ) || ( !beep && rail_beep_tab.activeFocus )
    sideBar.archiveShown = archive
    sideBar.beepShown = beep
    chatListModel.defaultChatAside = beep
    if( chats_list && window && ( icon_goes || !window.activeFocusItem ) )
      chats_list.takeFocus()
  }

  /** What pane's right column shows from an icon of the side bar: "archive", "beep", or "" for anything else. */
  function asideIn( pane )
  {
    const root = pane && !pane.detailClosing ? pane.detail.root : null
    if( !root )
      return ""
    if( sideBar.archiveShown && root.objectName === "archiveListScreen" )
      return "archive"
    return sideBar.beepShown && root.objectName === "conversationScreen" && root.isDefaultChat ? "beep" : ""
  }
  /** The same of the tab shown: the icon the bar's marker is on, "" while it is on a tab. */
  readonly property string asideOpen:
  {
    const loader = panes.count > 0 && tab_bar.currentIndex === shell.chatsTabIndex ? panes.itemAt( shell.chatsTabIndex ) : null
    return loader ? shell.asideIn( loader.item ) : ""
  }

  // As its row in the list opens it; already open, back to its first page.
  function openAside( key )
  {
    const chats = shell.pane( shell.chatsTabIndex )
    shell.showTab( shell.chatsTabIndex )
    if( shell.asideIn( chats ) === key )
    {
      if( chats.detail.depth > 1 )
        chats.detail.pop( null )
      return
    }
    if( key === "archive" )
    {
      chats.showPage( Qt.resolvedUrl( "screens/ArchiveListScreen.qml" ), {} )
      return
    }
    const beep = chatListModel.defaultChatAsMap()
    shell.openConversation( { chatId: beep.chatId, chatTitle: beep.title, chatColorHex: beep.colorHex, chatAvatarVersion: beep.avatarVersion } )
  }

  // The one way into Settings from outside its list -- the menu bar's
  // Settings... and About, the console banner's click, the connection
  // problems' banner, the profile's circles, the console's gui_show: its
  // section opened as the list opens it, then the page pushed over the
  // section when it is one of its rows'. On a computer or a tablet in the
  // Settings tab's right column; on a phone the sections are You's rows, so
  // there the section is pushed over You's list. Already there: nothing
  // piles up, and the section open stays the same object.
  function showSettingsPage( section_source, section_name, page_source, page_name )
  {
    if( shell.settingsInsideYou )
    {
      const you = shell.pane( shell.youTabIndex )
      shell.showTab( shell.youTabIndex )
      const section = you.master.depth > 1 ? you.master.get( 1 ) : null
      if( !section || section.objectName !== section_name )
      {
        if( you.master.depth > 1 )
          you.master.pop( null, StackView.Immediate )
        you.master.push( Qt.resolvedUrl( section_source ), {}, StackView.Immediate )
      }
      const top_page = you.master.currentItem
      if( page_source.length > 0 && page_name.length > 0 && top_page && top_page.objectName === page_name )
        return
      if( you.master.depth > 2 )
        you.master.pop( you.master.get( 1 ), StackView.Immediate )
      if( page_source.length > 0 )
        you.master.push( Qt.resolvedUrl( page_source ), {} )
      return
    }
    const settings = shell.pane( shell.settingsTabIndex )
    shell.showTab( shell.settingsTabIndex )
    const root = settings.detail.depth > 0 ? settings.detail.get( 0 ) : null
    if( !root || root.objectName !== section_name )
      settings.openInDetail( Qt.resolvedUrl( section_source ), {} )
    const top = settings.detail.currentItem
    if( page_source.length > 0 && page_name.length > 0 && top && top.objectName === page_name )
      return
    if( settings.detail.depth > 1 )
      settings.detail.pop( null, StackView.Immediate )
    if( page_source.length > 0 )
      settings.detail.push( Qt.resolvedUrl( page_source ), {} )
  }

  // The Android Back gesture (Qt.Key_Back): one screen back in the tab shown
  // -- its right column first, then its list's own stack; from a list with
  // nothing open, Chats; from Chats' list it is left to the system (the app
  // goes to the background). Only enabled while there is somewhere to go
  // back to, so the system gets the key otherwise. The Users list's
  // selection, first: Back ends it, as WhatsApp's.
  readonly property bool canGoBack:
  {
    if( shell.usersSelecting )
      return true
    const loader = panes.count > 0 ? panes.itemAt( tab_bar.currentIndex ) : null
    const current = loader ? loader.item : null
    if( !current )
      return false
    if( tab_bar.currentIndex === shell.chatsTabIndex && shell.chatBackGoesToOrigin )
      return true
    return current.detailHasBack || current.master.depth > 1 || tab_bar.currentIndex !== shell.chatsTabIndex
  }

  /** The Users tab shown, selecting: Back ends the selection before anything else. */
  readonly property bool usersSelecting: tab_bar.currentIndex === shell.usersTabIndex && userSelection.active

  function goBack()
  {
    const current = shell.currentPane()
    if( shell.usersSelecting )
      userSelection.end()
    else if( tab_bar.currentIndex === shell.chatsTabIndex && shell.chatBackGoesToOrigin )
      shell.backToChatOrigin()
    else if( current.detailHasBack )
      current.detail.back()
    else if( current.master.depth > 1 )
      current.master.back()
    else if( tab_bar.currentIndex !== shell.chatsTabIndex )
      shell.showTab( shell.chatsTabIndex )
  }

  Shortcut
  {
    sequence: "Back" // the key Android's Back gesture sends, not a desktop shortcut
    // A ring's page stays: it is answered or declined. A session's page over everything goes, its session going on.
    enabled: ( shell.canGoBack || shell.fullScreenSessionId.length > 0 ) && !ringController.ringFullScreen
    onActivated:
    {
      if( shell.fullScreenSessionId.length > 0 )
        shell.fullScreenSessionId = ""
      else
        shell.goBack()
    }
  }

  /** Settings as it was left: its tab, or on a phone You, which lists its sections. */
  function showSettings() { shell.showTab( shell.settingsInsideYou ? shell.youTabIndex : shell.settingsTabIndex ) }

  // The menu's "Tip of the day": the next tip not seen, on the Chats list's card.
  function showTipOfTheDay()
  {
    shell.showTab( shell.chatsTabIndex )
    tipController.showNow()
  }

  /** The page on top of Settings' column: the Settings tab's right column, or on a phone You's stack. */
  function settingsTop()
  {
    return shell.settingsInsideYou ? shell.pane( shell.youTabIndex ).master.currentItem
                                   : shell.pane( shell.settingsTabIndex ).detail.currentItem
  }
  function showAbout() { shell.showSettingsPage( "screens/CreditsScreen.qml", "creditsScreen", "", "" ) }
  // The console banner is over every screen, the Console page's too: there, nothing to do.
  function showConsoleSettings() { shell.showSettingsPage( "screens/ConsoleSettingsScreen.qml", "consoleSettingsScreen", "", "" ) }
  function showNetworkSettings() { shell.showSettingsPage( "screens/SettingsNetworkScreen.qml", "settingsNetwork", "", "" ) }
  function showOfficeSettings() { shell.showSettingsPage( "screens/SettingsOfficeScreen.qml", "settingsOffice", "", "" ) }
  // The firewall's banner: Settings > Network, its firewall card in view.
  function showFirewallSettings()
  {
    shell.showNetworkSettings()
    const page = shell.settingsTop()
    if( page && page.objectName === "settingsNetwork" )
      page.showFirewall()
  }
  // The wrong-clock page over whatever is on screen in the current tab --
  // pushed, so Back finds the chat or page under it -- and once, however
  // often the banner is tapped.
  /** The review of the colleagues who moved to the new BeeBEEP, from its top bar; already on top, kept. */
  function showFirstKeyReview()
  {
    const pane = shell.currentPane()
    const stack = pane.split ? pane.detail : pane.master
    if( stack.currentItem && stack.currentItem.objectName === "firstKeyReviewScreen" )
      return stack.currentItem
    const source = Qt.resolvedUrl( "screens/FirstKeyReviewScreen.qml" )
    return pane.split ? pane.pushInDetail( source, {} ) : pane.master.push( source, {} )
  }
  function showClock()
  {
    const pane = shell.currentPane()
    const stack = pane.split ? pane.detail : pane.master
    if( stack.currentItem && stack.currentItem.objectName === "clockScreen" )
      return stack.currentItem
    const source = Qt.resolvedUrl( "screens/ClockScreen.qml" )
    return pane.split ? pane.pushInDetail( source, {} ) : pane.master.push( source, {} )
  }
  /** A tool of the Apps tab (its one home) opened from outside the tab -- the menu bar: Apps shown, the tool in its right column; already there, kept. */
  function showAppsTool( source, name )
  {
    const apps = shell.pane( shell.appsTabIndex )
    shell.showTab( shell.appsTabIndex )
    const root = apps.detail.depth > 0 ? apps.detail.get( 0 ) : null
    if( root && root.objectName === name )
    {
      if( apps.detail.depth > 1 )
        apps.detail.pop( root, StackView.Immediate )
      return root
    }
    return apps.openInDetail( Qt.resolvedUrl( source ), {} )
  }
  function showLegacyImport() { shell.showAppsTool( "screens/LegacyImportScreen.qml", "legacyImportScreen" ) }
  function showFileTransfers() { shell.showAppsTool( "screens/FileTransfersScreen.qml", "fileTransfersScreen" ) }
  /** "Back up...": the Shell's one backup dialog, over whatever is shown. */
  function showBackup() { backup_dialog.open() }
  /** "Restore from a backup file...": the file picked, its header checked, the confirmation (RestoreBackupFlow.qml). */
  function showRestoreBackup() { restore_backup_flow.start() }

  /**
   * A game or a utility chosen in the menu bar's Apps menu: what its Start does, in the Apps tab -- one way to use it, it starts at
   * once; more, the Apps tab asks which.
   */
  function showApp( plugin_id )
  {
    const plugin = pluginController.plugin( plugin_id )
    if( !plugin.id )
      return
    const apps = shell.openScreen( "apps", {} )
    apps.start( plugin, apps )
  }

  // The screens the console's gui_show opens by name (ConsoleGuiController),
  // for the screenshots of the guides and the site: each one reached as a
  // person reaches it, in its own tab. A Settings page is its section, then
  // the page pushed over it.
  readonly property var settingsScreens: ( {
    "settings/preferences": [ "screens/SettingsPreferencesScreen.qml", "settingsPreferences", "", "" ],
    "settings/preferences/auto-download": [ "screens/SettingsPreferencesScreen.qml", "settingsPreferences", "screens/AutoDownloadScreen.qml", "" ],
    "settings/privacy": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "", "" ],
    "settings/privacy/bluetooth": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/BluetoothRecognitionScreen.qml", "bluetoothRecognitionScreen" ],
    "settings/privacy/beep-distance": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/BeepDistanceScreen.qml", "beepDistanceScreen" ],
    "settings/privacy/earlier-beeps": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/EarlierBeepsScreen.qml", "earlierBeepsScreen" ],
    "settings/privacy/blocked-businesses": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/BlockedBusinessesScreen.qml", "blockedBusinessesScreen" ],
    "settings/privacy/status-share": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/StatusShareScreen.qml", "" ],
    "settings/privacy/away-after": [ "screens/SettingsPrivacyScreen.qml", "settingsPrivacy", "screens/AwayAfterScreen.qml", "" ],
    "settings/notifications": [ "screens/SettingsNotificationsScreen.qml", "settingsNotifications", "", "" ],
    "settings/notifications/sound": [ "screens/SettingsNotificationsScreen.qml", "settingsNotifications", "screens/BeepSoundScreen.qml", "" ],
    "settings/audio": [ "screens/SettingsAudioScreen.qml", "settingsAudio", "", "" ],
    "settings/appearance": [ "screens/SettingsAppearanceScreen.qml", "settingsAppearance", "", "" ],
    "settings/appearance/theme": [ "screens/SettingsAppearanceScreen.qml", "settingsAppearance", "screens/ThemeModeScreen.qml", "" ],
    "settings/appearance/text-size": [ "screens/SettingsAppearanceScreen.qml", "settingsAppearance", "screens/TextSizeScreen.qml", "textSizeScreen" ],
    "settings/appearance/language": [ "screens/SettingsAppearanceScreen.qml", "settingsAppearance", "screens/LanguageScreen.qml", "" ],
    "settings/appearance/tips": [ "screens/SettingsAppearanceScreen.qml", "settingsAppearance", "screens/AllTipsScreen.qml", "" ],
    "settings/emoji-stickers": [ "screens/EmojiStickersScreen.qml", "emojiStickersScreen", "", "" ],
    "settings/general": [ "screens/SettingsGeneralScreen.qml", "settingsGeneral", "", "" ],
    "settings/general/shortcuts": [ "screens/SettingsGeneralScreen.qml", "settingsGeneral", "screens/ShortcutsScreen.qml", "" ],
    "settings/general/chat-windows": [ "screens/SettingsGeneralScreen.qml", "settingsGeneral", "screens/ChatWindowsScreen.qml", "" ],
    "settings/general/close-action": [ "screens/SettingsGeneralScreen.qml", "settingsGeneral", "screens/CloseActionScreen.qml", "" ],
    "settings/office": [ "screens/SettingsOfficeScreen.qml", "settingsOffice", "", "" ],
    "settings/office/add-circle": [ "screens/SettingsOfficeScreen.qml", "settingsOffice", "screens/AddCircleScreen.qml", "addCircleScreen" ],
    "settings/network": [ "screens/SettingsNetworkScreen.qml", "settingsNetwork", "", "" ],
    "settings/network/relay": [ "screens/SettingsNetworkScreen.qml", "settingsNetwork", "screens/RelayModeScreen.qml", "" ],
    "settings/network/effort": [ "screens/SettingsNetworkScreen.qml", "settingsNetwork", "screens/EffortLevelScreen.qml", "" ],
    "settings/security": [ "screens/SettingsSecurityScreen.qml", "settingsSecurity", "", "" ],
    "settings/data": [ "screens/SettingsDataScreen.qml", "settingsData", "", "" ],
    "settings/data/keep-messages": [ "screens/SettingsDataScreen.qml", "settingsData", "screens/KeepMessagesScreen.qml", "keepMessagesScreen" ],
    "settings/automation": [ "screens/ConsoleSettingsScreen.qml", "consoleSettingsScreen", "", "" ],
    "settings/help": [ "screens/SettingsHelpScreen.qml", "settingsHelp", "", "" ],
    "settings/help/crashReport": [ "screens/SettingsHelpScreen.qml", "settingsHelp", "screens/CrashReportScreen.qml", "" ],
    "settings/about": [ "screens/CreditsScreen.qml", "creditsScreen", "", "" ]
  } )
  // The Apps tab's tools by name, each its page and objectName in the tab's right column.
  readonly property var appsScreens: ( {
    "apps/transfers": [ "screens/FileTransfersScreen.qml", "fileTransfersScreen" ],
    "apps/preset-messages": [ "screens/PresetMessagesScreen.qml", "presetMessagesScreen" ],
    "apps/import": [ "screens/LegacyImportScreen.qml", "legacyImportScreen" ],
    "apps/loads": [ "screens/PluginLoadNoticesScreen.qml", "pluginLoadNoticesScreen" ],
    "apps/catalogue": [ "screens/CatalogueScreen.qml", "catalogueScreen" ],
    "apps/info": [ "screens/MiniAppInfoScreen.qml", "miniAppInfoScreen" ] // a Mini App's card: properties { pluginId }
  } )
  // The backup's dialog, its sheet and the restore's confirmation, over whatever is shown: their properties start a
  // backup ("startAsked"), make up a progress (the sheet's) or pick a file -- a Debug build's only (ConsoleGuiController).
  readonly property var debugBuildScreenNames: [ "backup", "backup/sheet", "backup/restore" ]
  readonly property var screenNames: [ "chats", "chats/archive", "chats/new-group", "chats/transfers", "chat", "chat/details", "chat/details/invite", "chat/details/keep-messages", "chat/archive", "chat/poll", "chat/poll-votes", "chat/forward", "chat/code", "chat/code-viewer", "users", "users/add", "users/search-ways", "user", "apps", "apps/preset-messages/edit", "settings", "you", "you/profile", "you/profile/avatar-crop", "you/edit", "clock" ]
    .concat( Object.keys( shell.appsScreens ) ).concat( Object.keys( shell.settingsScreens ) ).concat( shell.debugBuildScreenNames )

  /**
   * Opens name (one of screenNames) with args: chatId, userId, archiveId,
   * and properties set on the screen opened (a name typed into a field, a
   * question asked); false when it names nothing to open. **A property
   * named "...Asked" is set last**: it acts, as a press would, on the state
   * the others set (a password typed, then "Back up" pressed) -- the
   * console hands them in its own order.
   */
  function showScreen( name, args )
  {
    const screen = shell.openScreen( name, args )
    if( !screen )
      return false
    const properties = args.properties || {}
    const keys = Object.keys( properties )
    const asked = function( key ) { return key.endsWith( "Asked" ) }
    for( const key of keys.filter( key => !asked( key ) ).concat( keys.filter( asked ) ) )
      screen[ key ] = properties[ key ]
    return true
  }

  /** showScreen()'s navigation: the screen opened, or null. */
  function openScreen( name, args )
  {
    // The backup's dialogs too, which a tab's change leaves open: each name opens its own afresh.
    backup_dialog.close()
    backup_sheet.close()
    restore_backup_flow.closeAll()
    if( name === "backup" )
    {
      shell.showBackup()
      return backup_dialog
    }
    if( name === "backup/sheet" )
    {
      backup_sheet.open() // bound to the backup's progress as it opens; the properties set after replace it
      return backup_sheet
    }
    if( name === "backup/restore" )
      return restore_backup_flow // its pickedFile picks a file, as the file picker would
    const users_index = shell.usersTabIndex
    const you_index = shell.youTabIndex
    const tab_root = function( index )
    {
      shell.showTab( index )
      const tab = shell.pane( index )
      tab.goToRoot()
      return tab.master.currentItem
    }
    if( name === "chats" )
      return tab_root( shell.chatsTabIndex )
    if( name === "users" )
      return tab_root( users_index )
    if( name === "apps" )
      return tab_root( shell.appsTabIndex )
    if( name === "apps/preset-messages/edit" )
    {
      // A new preset being written: its form over the list, as the list's "+" opens it.
      const presets = shell.openScreen( "apps/preset-messages", args )
      return presets ? presets.StackView.view.push( Qt.resolvedUrl( "screens/PresetMessageEditScreen.qml" ), {} ) : null
    }
    const tool = shell.appsScreens[ name ]
    if( tool )
    {
      tab_root( shell.appsTabIndex )
      return shell.showAppsTool( tool[ 0 ], tool[ 1 ] )
    }
    if( name === "settings" )
      return tab_root( shell.settingsInsideYou ? you_index : shell.settingsTabIndex )
    if( name === "you" )
      return tab_root( you_index )
    if( name === "you/profile" )
    {
      // A computer's You is the profile; a phone's opens it from its identity row.
      const you_root = tab_root( you_index )
      return shell.settingsInsideYou ? shell.pane( you_index ).showPage( Qt.resolvedUrl( "screens/MyProfileScreen.qml" ), {} ) : you_root
    }
    if( name === "you/profile/avatar-crop" )
    {
      // The avatar's crop over Your profile, on the picture at properties.picture (a file's path): taken here, not set on the screen.
      const properties = args.properties || {}
      const picture = properties.picture || ""
      delete properties.picture
      if( picture.length === 0 )
        return null
      const profile = shell.openScreen( "you/profile", args )
      return profile ? profile.cropAvatar( fileTransferController.fileUrl( picture ) ) : null
    }
    if( name === "chats/new-group" )
    {
      tab_root( shell.chatsTabIndex )
      return shell.pane( shell.chatsTabIndex ).showPage( Qt.resolvedUrl( "screens/CreateGroupScreen.qml" ), {} )
    }
    if( name === "chats/transfers" )
    {
      tab_root( shell.chatsTabIndex )
      return shell.pane( shell.chatsTabIndex ).showPage( Qt.resolvedUrl( "screens/FileTransfersScreen.qml" ), {} )
    }
    if( name === "chats/archive" )
    {
      tab_root( shell.chatsTabIndex )
      return shell.pane( shell.chatsTabIndex ).showPage( Qt.resolvedUrl( "screens/ArchiveListScreen.qml" ), {} )
    }
    if( name === "chat/archive" )
    {
      // An archive by its id, over the Archive list; or a linked chat's, over the chat.
      if( args.archiveId )
      {
        if( !chatArchiveListModel.archiveAsMap( args.archiveId ).archiveId )
          return null
        const list = shell.openScreen( "chats/archive", args )
        return list ? list.StackView.view.push( Qt.resolvedUrl( "screens/ArchiveViewerScreen.qml" ), { archiveId: args.archiveId } ) : null
      }
      const linked = chatArchiveListModel.archiveForChat( args.chatId )
      if( !linked.archiveId )
        return null
      const conversation = shell.openScreen( "chat", args )
      return conversation ? conversation.StackView.view.push( Qt.resolvedUrl( "screens/ArchiveViewerScreen.qml" ), { archiveId: linked.archiveId } ) : null
    }
    if( name === "chat/code" || name === "chat/code-viewer" )
    {
      // Code to send over its chat, as the "+" opens it; or a code read whole, its code a property set after.
      const conversation = shell.openScreen( "chat", args )
      if( !conversation )
        return null
      conversation.StackView.view.pop( conversation, StackView.Immediate ) // a page already open over it: replaced, not piled
      return name === "chat/code" ? conversation.StackView.view.push( Qt.resolvedUrl( "screens/CodeComposeScreen.qml" ), { chatId: args.chatId } )
                                  : conversation.StackView.view.push( Qt.resolvedUrl( "screens/CodeViewerScreen.qml" ), {} )
    }
    if( name === "chat/poll" || name === "chat/poll-votes" )
    {
      // A new poll over its chat, as the "+" opens it; or a poll's votes, its messageUuid a property set after.
      const conversation = shell.openScreen( "chat", args )
      if( !conversation )
        return null
      conversation.StackView.view.pop( conversation, StackView.Immediate ) // a page already open over it: replaced, not piled
      return name === "chat/poll" ? conversation.StackView.view.push( Qt.resolvedUrl( "screens/PollCreateScreen.qml" ), { chatId: args.chatId } )
                                  : conversation.StackView.view.push( Qt.resolvedUrl( "screens/PollVotesScreen.qml" ), {} )
    }
    if( name === "chat/forward" )
    {
      // The recipient picker over its chat, as a message's Forward opens it; the messages a property set after.
      const conversation = shell.openScreen( "chat", args )
      if( !conversation )
        return null
      conversation.StackView.view.pop( conversation, StackView.Immediate ) // a page already open over it: replaced, not piled
      return conversation.StackView.view.push( Qt.resolvedUrl( "screens/ForwardScreen.qml" ), {} )
    }
    if( name === "chat/details/invite" )
    {
      const details = shell.openScreen( "chat/details", args )
      if( !details || details.objectName !== "groupDetailScreen" )
        return null
      return details.StackView.view.push( Qt.resolvedUrl( "screens/AddGroupMemberScreen.qml" ), { groupId: args.chatId } )
    }
    if( name === "chat/details/keep-messages" )
    {
      const details = shell.openScreen( "chat/details", args )
      return details ? details.StackView.view.push( Qt.resolvedUrl( "screens/KeepMessagesScreen.qml" ), { chatId: args.chatId } ) : null
    }
    if( name === "chat" || name === "chat/details" )
    {
      const chat = chatListModel.chatAsMap( args.chatId )
      if( !chat.title )
        return null
      // No origin: a script's Back is always the Chats list's.
      const conversation = shell.openConversation( { chatId: args.chatId, chatTitle: chat.title, chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion,
                                                      noOrigin: true } )
      if( name === "chat" )
        return conversation
      // What its header opens: a group's detail, the person's, or the people BEEP reaches now (an empty list says so).
      const group = chatListModel.groupAsMap( args.chatId )
      conversation.StackView.view.pop( conversation, StackView.Immediate ) // a detail already open over it: replaced, not piled
      if( group.isDefault === true )
        return conversation.StackView.view.push( Qt.resolvedUrl( "screens/DefaultChatPeopleScreen.qml" ), {} )
      const is_group = Object.keys( group ).length > 0
      return conversation.StackView.view.push( Qt.resolvedUrl( is_group ? "screens/GroupDetailScreen.qml" : "screens/ContactDetailScreen.qml" ),
                                               is_group ? { groupId: args.chatId } : { userId: args.chatId } )
    }
    if( name === "users/add" || name === "users/search-ways" || name === "user" )
    {
      if( name === "user" && !userListModel.userAsMap( args.userId ).displayName )
        return null
      tab_root( users_index )
      if( name === "user" )
        return shell.pane( users_index ).showPage( Qt.resolvedUrl( "screens/ContactDetailScreen.qml" ), { userId: args.userId } )
      const add_users = shell.pane( users_index ).showPage( Qt.resolvedUrl( "screens/SearchUsersScreen.qml" ), {} )
      if( name === "users/add" )
        return add_users
      return add_users.StackView.view.push( Qt.resolvedUrl( "screens/SearchWaysScreen.qml" ), {}, StackView.Immediate )
    }
    if( name === "clock" )
    {
      tab_root( shell.chatsTabIndex )
      return shell.pane( shell.chatsTabIndex ).showPage( Qt.resolvedUrl( "screens/ClockScreen.qml" ), {} )
    }
    if( name === "you/edit" )
    {
      tab_root( you_index )
      return shell.pane( you_index ).showPage( Qt.resolvedUrl( "screens/HomeScreen.qml" ), {} )
    }
    const page = shell.settingsScreens[ name ]
    if( !page )
      return null
    shell.showSettingsPage( page[ 0 ], page[ 1 ], page[ 2 ], page[ 3 ] )
    return shell.settingsTop()
  }

  /** The "+N" beside bar: the states folded behind it while it is the state shown, else 0. */
  function moreStatesBeside( bar )
  {
    return topBars.shownState === bar ? topBars.moreStates : 0
  }

  // Ctrl+F / Cmd+F (appActions.find): the search inside the conversation
  // on screen, if one is; else the search of the list on screen -- Chats
  // or Users, its list uncovered; from anywhere else, Chats'. On two
  // columns the keyboard's focus chooses: inside the list's column, the
  // list's search even with a conversation beside it.
  function showSearch()
  {
    const own = shell.ownPage()
    if( own !== null )
    {
      if( own.revealChatSearch )
        own.revealChatSearch()
      return // over its chat, a page with something half written: it stays
    }
    const pane = shell.currentPane()
    const top = ( pane.split ? pane.detail : pane.master ).currentItem
    const in_list = pane.split && pane.wide && shell.holdsFocus( pane.master ) // a list covered keeps its focus: not chosen then
    if( !in_list && top && top.revealChatSearch && top.revealChatSearch() )
      return
    const source = shell.screens[ tab_bar.currentIndex ].source
    const is_list = source === "screens/ChatsScreen.qml" || source === "screens/ContactsScreen.qml"
    if( !is_list )
      shell.showTab( shell.chatsTabIndex )
    const list_pane = shell.currentPane()
    if( list_pane.master.depth > 1 )
      list_pane.master.pop( null, StackView.Immediate )
    if( list_pane.detailCovers )
      list_pane.detail.clear( StackView.Immediate )
    const list = list_pane.master.get( 0 )
    if( list && list.revealSearch )
      list.revealSearch( "" )
  }

  // The preset messages' own key and menu entry (appActions.presetMessages):
  // in the conversation on screen, with its composer, the picker opens or
  // closes; anywhere else, their list in Apps, their one home.
  function showPresetMessages()
  {
    const own = shell.ownPage()
    if( own !== null && own.togglePresetMessages && own.togglePresetMessages() )
      return
    shell.comeForward()
    const pane = shell.currentPane()
    const stack = pane.split ? pane.detail : pane.master
    const top = stack.currentItem
    if( top && top.togglePresetMessages && top.togglePresetMessages() )
      return
    shell.showAppsTool( "screens/PresetMessagesScreen.qml", "presetMessagesScreen" )
  }

  /** The page on top in the chat's own window that has the focus; null with none. */
  function ownPage()
  {
    const notices = chatWindows !== null ? shell.chatNotices( chatWindows.activeChat ) : null
    return notices ? notices.page : null
  }

  /** A command given in a chat's own window (its keys, the Mac's menu bar) opens a screen of the main one: that comes in front. */
  function comeForward()
  {
    if( chatWindows !== null && chatWindows.activeChat )
      chatWindows.mainWindowRequested()
  }

  AppActionRouter { navigator: shell }

  // A plugin session's screen: the plugin's own QML inside BeeBEEP's
  // PluginSessionScreen, where SessionScreenPlacement says -- in a window of
  // its own (a call, a screen share, a desktop's game in a web view; on a
  // phone a call or a share takes the whole screen instead, the tabs
  // included, as a phone's own call screen), else over its chat in the Chats
  // tab's right column, whichever tab is on screen; on a phone a game's web
  // view is kept by a MiniAppViewHost first, and the screen borrows it.
  // Opened by itself when a session starts, again from the sessions list,
  // the card, the in-call bar or the game's bar.
  // A session already on screen (a Resume pressed inside its own screen starts
  // it again, and sessionStarted comes with it) is not opened twice.
  function openPluginSession( session_id )
  {
    if( pluginController.sessionScreenUrl( session_id ).toString().length === 0 )
      return // the session lives in the chat alone
    const placement = pluginController.sessionScreenPlacement( session_id )
    // **Deliberately the layout's phone, not the platform's**: on a phone a game is a "host", never a "window", so there
    // only a call or a screen share comes here; a computer forced to the phone layout shows its windows as a phone
    // does, a game's included (its page then lives as long as the full screen).
    if( placement === "window" && formFactor.isPhone )
    {
      shell.fullScreenSessionId = session_id
      return
    }
    if( placement === "window" )
    {
      // The session locked: no window opens before the return (sessionActivity), when each session still live opens its own.
      if( !sessionActivity.sessionActive )
      {
        if( shell.sessionWindowsAtReturn.indexOf( session_id ) < 0 )
          shell.sessionWindowsAtReturn.push( session_id )
        return
      }
      const open_window = shell.pluginSessionWindows[ session_id ]
      if( open_window )
      {
        open_window.raise()
        open_window.requestActivate()
        return
      }
      const window = plugin_session_window_component.createObject( null, { sessionId: session_id } )
      shell.pluginSessionWindows[ session_id ] = window
      window.gone.connect( function() { delete shell.pluginSessionWindows[ session_id ] } )
      window.place()
      window.show()
      return
    }
    if( placement === "host" )
      shell.keepMiniAppView( session_id )
    const tab_index = shell.sessionScreenTab( session_id, placement )
    const tab = shell.pane( tab_index )
    shell.showTab( tab_index )
    if( tab.detail.currentItem && tab.detail.currentItem.sessionId === session_id )
      return
    tab.pushInDetail( Qt.resolvedUrl( "screens/PluginSessionScreen.qml" ), { sessionId: session_id } )
  }

  /**
   * The tab whose right column shows session_id's screen. A session with others is over its chat. **One for one lives in
   * no chat**: Apps, where it was played from -- or over the chat whose "+" opened it, while that chat is in the column.
   * A page in the browser already shown by the other tab stays there: a second screen would launch the page anew.
   */
  function sessionScreenTab( session_id, placement )
  {
    const session = pluginController.session( session_id )
    if( session.solo !== true )
      return shell.chatsTabIndex
    const chat = session.openedFromChat ? shell.pane( shell.chatsTabIndex ).detail.get( 0 ) : null
    const wanted = chat && chat.objectName === "conversationScreen" && chat.chatId === session.openedFromChat ? shell.chatsTabIndex : shell.appsTabIndex
    if( placement === "host" )
      return wanted // its view is lent to whichever screen shows it
    const other = wanted === shell.chatsTabIndex ? shell.appsTabIndex : shell.chatsTabIndex
    const shown = shell.pane( other ).detail.currentItem
    return shown && shown.sessionId === session_id ? other : wanted
  }

  /** What openConversation() takes for chat_id, a chat of the list or a person not written to yet; null when there is neither (a group left, a contact removed). */
  function conversationProps( chat_id )
  {
    if( !chat_id )
      return null
    const chat = chatListModel.chatAsMap( chat_id )
    if( chat.title )
      return { chatId: chat.chatId, chatTitle: chat.title, chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion }
    const user = userListModel.userAsMap( chat_id )
    return user.displayName ? { chatId: user.userId, chatTitle: user.displayName, chatColorHex: user.colorHex, chatAvatarVersion: user.avatarVersion } : null
  }

  /** session_id's page is in sight: in its window or on a phone's screen. A page in the browser is the browser's to show: always. */
  function miniAppPageInSight( session_id )
  {
    if( !miniAppView.webViewInUse )
      return true
    const host = miniAppView.host( session_id )
    if( host )
      return host.onScreen
    const page_window = shell.pluginSessionWindows[ session_id ]
    return page_window ? page_window.visible && page_window.visibility !== Window.Minimized : shell.fullScreenSessionId === session_id
  }

  /**
   * A picture made in a Mini App goes in a chat's strip, where the person sends it or not: the chat the Mini App was
   * opened from, else the one the person picks. **Only from a page in sight**: a parked page moves nothing on screen.
   */
  function placeMiniAppImage( session_id )
  {
    if( !shell.miniAppPageInSight( session_id ) )
    {
      miniAppImages.decline( session_id )
      return
    }
    if( screenshotTaker.pasteBlockedNote.length > 0 ) // no chat could take it: said before one is asked for
    {
      miniAppImages.decline( session_id )
      shell.showSnackbarInFront( screenshotTaker.pasteBlockedNote, 5000 )
      return
    }
    const props = shell.conversationProps( pluginController.session( session_id ).openedFromChat )
    if( props )
    {
      shell.putMiniAppImage( session_id, props )
      return
    }
    if( chatWindows !== null )
      chatWindows.mainWindowRequested()
    shell.showTab( shell.appsTabIndex )
    const page = shell.pane( shell.appsTabIndex ).pushInDetail( Qt.resolvedUrl( "screens/MiniAppImageChatScreen.qml" ), { sessionId: session_id } )
    page.chatChosen.connect( function( chat_id ) { shell.putMiniAppImage( session_id, shell.conversationProps( chat_id ) ) } )
  }

  /** The chat comes forward as for a file dropped on its row, and takes the picture; the Mini App's own page over it steps back, still alive. */
  function putMiniAppImage( session_id, props )
  {
    if( !props )
    {
      miniAppImages.decline( session_id )
      return
    }
    if( chatWindows !== null && !chatWindows.openChats.includes( props.chatId ) && !chatWindows.opensApart( props.chatId ) )
      chatWindows.mainWindowRequested()
    const conversation = shell.openConversation( props )
    if( !conversation )
    {
      miniAppImages.decline( session_id )
      return
    }
    const stack = conversation.StackView.view
    if( stack && stack.currentItem !== conversation && stack.currentItem.sessionId === session_id )
      stack.pop( conversation )
    conversation.takeMiniAppImage( session_id )
  }

  Connections
  {
    target: miniAppImages
    function onImageReady( session_id ) { shell.placeMiniAppImage( session_id ) }
  }

  /** The sessions that asked for a window while the session was locked, by id: opened at the return if still live. */
  property var sessionWindowsAtReturn: []

  Connections
  {
    target: sessionActivity
    function onSessionActiveChanged()
    {
      if( !sessionActivity.sessionActive )
        return
      const session_ids = shell.sessionWindowsAtReturn
      shell.sessionWindowsAtReturn = []
      for( const session_id of session_ids )
      {
        const state = pluginController.session( session_id ).state
        if( state !== undefined && state !== "ended" )
          shell.openPluginSession( session_id ) // resolved now: one that ended meanwhile opens nothing
      }
    }
  }

  /** The session whose screen covers a phone's whole screen; empty while none does. Back leaves it, the session going on. */
  property string fullScreenSessionId: ""

  /** The PluginSessionWindows open, by session id -- so a session gets one window, not one per start. */
  property var pluginSessionWindows: ( {} )

  /** A phone's MiniAppViewHosts, one per live mini-app session running here; reassigned on every change, so the bar follows. */
  property var miniAppViewHosts: []

  /** The host of session_id's web view, made once while the session runs here and gone with it (its `finished`). */
  function keepMiniAppView( session_id )
  {
    if( miniAppView.host( session_id ) )
      return
    const host = mini_app_view_host_component.createObject( mini_app_view_parking, { sessionId: session_id } )
    host.finished.connect( function()
    {
      shell.miniAppViewHosts = shell.miniAppViewHosts.filter( function( h ) { return h !== host } )
      host.destroy()
    } )
    shell.miniAppViewHosts = shell.miniAppViewHosts.concat( [ host ] )
  }

  Component
  {
    id: mini_app_view_host_component
    MiniAppViewHost {}
  }

  // Where the hosts keep a view while no screen shows it: hidden, the window's size, the page alive.
  Item
  {
    id: mini_app_view_parking
    anchors.fill: parent
    visible: false
  }

  Component
  {
    id: plugin_session_window_component
    PluginSessionWindow {}
  }

  Connections
  {
    target: pluginController
    function onSessionStarted( session_id ) { shell.openPluginSession( session_id ) }
    function onOpenSessionRequested( session_id ) { shell.openPluginSession( session_id ) }
    function onNoticeRequested( text ) { shell.showSnackbarInFront( text, 5000 ) }
    // **Deliberately the controller's own state**, as PluginSessionWindow's: the page goes with its session.
    function onSessionsChanged()
    {
      if( shell.fullScreenSessionId.length === 0 )
        return
      const state = pluginController.session( shell.fullScreenSessionId ).state
      if( state === undefined || state === "ended" )
        shell.fullScreenSessionId = ""
    }
  }

  // What the loader refused this run, shown once when the Shell comes up; the
  // Apps tab lists it for the run.
  Component.onCompleted:
  {
    consoleGuiController.shell = shell // the console's gui_show reaches showScreen() below
    shell.applyStartTab() // after the first run the saved data has long landed
    shell.sayLoadNotices()
  }

  /**
   * What the plugin loader refused, said once as the window comes up: **one line, never every notice whole** -- an
   * iPhone's five old folders, each with its container's whole path, covered the screen -- and a tap on it opens the
   * page that lists them (Apps > Could not be loaded), where the Apps tab's row leads as well.
   */
  function sayLoadNotices()
  {
    const count = pluginController.loadNotices.length
    if( count > 0 )
      shell.showSnackbar( qsTr( "%n plugin(s) could not be loaded", "", count ), 8000, "", "apps/loads" )
  }

  /**
   * True while something covers the whole window -- the splash, on a cold
   * start. A popup is drawn over everything, the cover included, so a
   * snackbar asked for meanwhile waits and is shown, for its whole time,
   * when the cover goes.
   */
  property bool covered: false

  /**
   * The band under a game's lent web view on the shown screen (PluginSessionScreen.gameNoticeClearance), its height;
   * 0 with none. The view is native, drawn above the scene, and hides while anything of the Overlay is over it: **the
   * snackbar goes in the band**, at the bottom as everywhere, and never passes two lines there -- the game stays in
   * sight, and the header's Back free.
   */
  readonly property real gameNoticeClearance:
  {
    const loader = panes.count > 0 ? panes.itemAt( tab_bar.currentIndex ) : null
    const top = loader && loader.item && loader.item.detail ? loader.item.detail.currentItem : null
    return top && top.gameNoticeClearance !== undefined ? top.gameNoticeClearance : 0
  }

  /**
   * The shown screen's content is a lent web view, above the scene, and the system can draw a notice over it: the notice
   * goes there (systemBanner), never in the snackbar, which the view would cover. One already in the snackbar moves.
   */
  readonly property bool noticesGoOverAView:
  {
    const loader = panes.count > 0 ? panes.itemAt( tab_bar.currentIndex ) : null
    const top = loader && loader.item && loader.item.detail ? loader.item.detail.currentItem : null
    return systemBanner.available && top !== null && top.showsLentView === true
  }

  // Where a line or a question is said, with chats in windows of their own:
  // what names a chat, in that chat's window; what the person just asked for,
  // in the window they asked it from; the rest here while this window can be
  // seen, else in the chat window used last. **Never in a window nobody
  // sees**: with none to be seen the line waits here for the window's return.

  /** This window cannot be seen: in the tray or minimized. A phone's window is left to its system. */
  readonly property bool putAway: !shell.onPhoneOrTablet && ( shell.Window.visibility === Window.Hidden || shell.Window.visibility === Window.Minimized )
  readonly property bool windowActive: shell.Window.active && notificationController.applicationInFront
  onWindowActiveChanged: if( shell.windowActive ) shell.frontChat = 0
  /** The chat whose own window the person used last; 0 for this window. It stays while a dialog of the system has the keyboard. */
  property var frontChat: 0

  /** chat_id's own window's notices; null while it has none. */
  function chatNotices( chat_id ) { return chatWindows !== null && chat_id ? chatWindows.noticesOf( chat_id ) : null }
  /** The notices of the window the person is in. */
  function frontNotices() { return shell.chatNotices( shell.frontChat ) || window_notices }
  /** Where what belongs to no chat is said. */
  function generalNotices()
  {
    const front = shell.putAway ? shell.chatNotices( shell.frontChat ) : null
    return front !== null && !front.putAway ? front : window_notices
  }

  /** A line that belongs to no chat. With a screen it is this window's: only this one has the tabs. */
  function showSnackbar( text, msecs, session_id, screen, action )
  {
    const notices = screen ? window_notices : shell.generalNotices()
    notices.showSnackbar( text, msecs, session_id, screen, action )
  }
  /** The answer to what the person just asked for. */
  function showSnackbarInFront( text, msecs, action ) { shell.frontNotices().showSnackbar( text, msecs, "", "", action ) }
  /** A line about a chat. */
  function showSnackbarFor( chat_id, text, msecs, session_id )
  {
    const notices = shell.chatNotices( chat_id ) || shell.generalNotices()
    notices.showSnackbar( text, msecs, session_id )
  }

  function withdrawSessionSnackbar( session_id )
  {
    window_notices.withdrawSessionSnackbar( session_id )
    const chats = chatWindows !== null ? chatWindows.openChats : []
    for( const chat_id of chats )
    {
      const notices = shell.chatNotices( chat_id )
      if( notices !== null )
        notices.withdrawSessionSnackbar( session_id )
    }
  }

  // One entry per tab: key (what the tabs are found by), title shown to
  // the user, source resolved relative to this file, icon and iconSelected
  // names under assets/icons/ (IconSource.source() makes the URL). The You tab (isAvatarTab) shows the local
  // user's own generated avatar instead of an icon, in both delegates below.
  // Search is not a tab but ContactsScreen.qml's own "+" (a search icon right
  // next to "+" would be too easy to mis-tap).
  //
  // **The list is chosen by the device, fixed for the run**, as WhatsApp
  // does: a phone has Chats, Users, Apps, You, with
  // Settings' sections inside You (YouScreen.qml) as WhatsApp's iPhone "You"
  // tab; a computer or a tablet keeps Settings as a tab, on the rail at its
  // foot beside You (foot), as WhatsApp Desktop's settings and profile, and
  // its You is the profile itself (MyProfileScreen.qml). Never by the
  // window's width or orientation: the panes and their stacks are made per
  // index, and a list that changed under them would lose the person's place;
  // a turned phone keeps Settings inside You.
  //
  // split: the tab's list and what it opens side by side on a wide window
  // (TabPane.qml), placeholder what the right column says while empty
  // (placeholderSource, a screen of its own in its place), firstDetail what
  // it opens by itself instead (Settings' first section); readableWidth
  // narrower than the pages' own for You, one centred column of a profile's
  // width on a wide window.
  readonly property var screens: formFactor.isPhone
    ? [ shell.chatsTab, shell.usersTab, shell.appsTab,
        { key: "you", title: qsTr( "You" ), source: "screens/YouScreen.qml", isAvatarTab: true, readableWidth: 560, foot: true } ]
    : [ shell.chatsTab, shell.usersTab, shell.appsTab,
        { key: "settings", title: qsTr( "Settings" ), source: "screens/SettingsScreen.qml", icon: "settings", iconSelected: "settings-fill",
          split: true, firstDetail: shell.firstSettingsSection, foot: true },
        { key: "you", title: qsTr( "You" ), source: "screens/MyProfileScreen.qml", isAvatarTab: true, readableWidth: 560, foot: true } ]
  // Settings' first section, open beside the list on a wide window: General, except where it has no row (an iPad, as
  // SettingsSectionList.qml shows it), then Preferences.
  readonly property string firstSettingsSection: ( Qt.platform.os !== "android" && Qt.platform.os !== "ios" ) || runInBackground.available
    ? "screens/SettingsGeneralScreen.qml" : "screens/SettingsPreferencesScreen.qml"
  //: A title or section name: the noun.
  readonly property var chatsTab: ( { key: "chats", title: qsTr( "Chats" ), source: "screens/ChatsScreen.qml", icon: "chat", iconSelected: "chat-fill",
                                      split: true, placeholder: qsTr( "Select a chat to start messaging" ) } )
  readonly property var usersTab: ( { key: "users", title: qsTr( "Users" ), source: "screens/ContactsScreen.qml", icon: "users", iconSelected: "users-fill",
                                      split: true, placeholderSource: "components/UsersPlaceholder.qml" } )
  readonly property var appsTab: ( { key: "apps", title: qsTr( "Apps" ), source: "screens/AppsScreen.qml", icon: "apps", iconSelected: "apps-fill",
                                     split: true, placeholder: qsTr( "Choose a tool or a Mini App" ) } )

  // The bottom bar's labels, all of them or none: with five tabs on a
  // computer's narrow window a long translation ("Impostazioni") does not
  // fit its fifth of 320 px, and an elided word helps nobody -- the icons
  // alone then, each still named for a screen reader. Measured, never
  // assumed: English fits at 320, Italian from about 350, a phone's four
  // tabs everywhere.
  FontMetrics
  {
    id: tab_label_metrics
    font.pointSize: theme.fontSizeCaption - 1 // NavTab's own
  }
  readonly property real widestTabLabel: Math.max( 0, ...shell.screens.map( tab => tab_label_metrics.advanceWidth( tab.title ) ) )
  readonly property bool barShowsLabels: shell.widestTabLabel + 8 <= shell.width / Math.max( 1, shell.screens.length )

  // The master column's width on a wide window -- the list stays a
  // readable, phone-like column and the conversation takes the rest: 380,
  // narrowing to the narrowest phone's width just above the breakpoint, so
  // the conversation never gets less than the list does.
  readonly property int masterPaneWidth: Math.max( formFactor.narrowestColumnWidth,
                                                   Math.min( 380, shell.width - shell.railWidth - 1 - formFactor.narrowestColumnWidth ) )
  // The side rail's width; FormFactor's wideBreakpoint counts it.
  readonly property int railWidth: 72

  // The avatar tab's own icon is a real image filling its whole square,
  // unlike every other tab's icon (a stroke glyph with built-in visual
  // padding) -- at the same theme.tabIconSize it reads as noticeably
  // larger, crowding the tab's own edge. **The face a few px smaller, the
  // box the same**: the provider draws it inset in a transparent margin,
  // so its label sits on the others' line and NavTab's pill, sized for a
  // tabIconSize icon, holds it like theirs.
  readonly property int avatarTabFacePercent: Math.round( 100 * ( theme.tabIconSize - 4 ) / theme.tabIconSize )

  // Built once per appController change, not inline in two delegates --
  // same "image://useravatar/..." URL AvatarImage.qml's own Image builds,
  // duplicated here (rather than reusing that component) since
  // NavTab's own icon.source takes a plain url, not a component.
  readonly property string localAvatarIconSource: "image://useravatar/" + appController.localUserId + "/"
    + appController.localAvatarVersion + "/" + encodeURIComponent( appController.localDisplayName )
    + "/" + encodeURIComponent( appController.localColorHex ) + "/" + shell.avatarTabFacePercent

  // An icon of the side bar that is no tab: the Archive's and BEEP's. Its
  // word on hover, as IconButton's: in the list it stood beside the picture.
  component RailAside: NavTab
  {
    id: rail_aside

    /** "archive" or "beep". */
    required property string key

    width: parent ? parent.width : implicitWidth
    showLabel: false
    checked: shell.asideOpen === rail_aside.key
    onClicked: shell.openAside( rail_aside.key )
    badgeCountPhrase: qsTr( "%n unread", "", rail_aside.badgeCount )

    PlainToolTip
    {
      parent: rail_aside
      delay: 600
      visible: rail_aside.hovered && rail_aside.visible
      plainText: rail_aside.text
    }
  }

  // The whole shell's safe area, read here rather than on shell itself.
  // **Deliberately a sibling, never an ancestor of another SafeArea reader**:
  // Qt 6.12 inherits an item's margins from its closest ancestor with a
  // SafeArea attached, and when a subtree enters the window after the insets
  // are known (this Shell replacing FirstRunScreen, a screen pushed on a
  // StackView) the descendants recompute before that ancestor does, then keep
  // its stale zero -- every header under shell would miss the status bar.
  // With no reader above them they inherit from the window instead, which is
  // always current.
  Item
  {
    id: shell_safe_area
    anchors.fill: parent
  }

  // Left/right insets (a phone in landscape, the notch on one side) are
  // consumed once, here: every descendant then reads zero for them. Top
  // and bottom are left to the components touching those edges (Main.qml's
  // own comment on the edge-to-edge window) -- the rail, the offline
  // banner or a screen header, the TabBar, a conversation's composer --
  // so their own background runs to the physical edge.
  // Hidden while a phone's ring page or a session's page covers it: neither
  // the Tab key nor a screen reader's swipe may reach what lies under them.
  RowLayout
  {
    objectName: "shellContent"
    visible: !ringController.ringFullScreen && shell.fullScreenSessionId.length === 0
    anchors.fill: parent
    anchors.leftMargin: shell_safe_area.SafeArea.margins.left
    anchors.rightMargin: shell_safe_area.SafeArea.margins.right
    spacing: 0

    // Side rail -- shown instead of the bottom TabBar once the window is
    // wide enough (see isWide). Drives the same tab_bar.currentIndex, so
    // there is exactly one piece of navigation state regardless of which
    // control is currently visible. A Rectangle wrapper (rather than a
    // background on Column itself, which isn't a Control and has no such
    // property) so this reads as a distinct navigation surface from the
    // screen content beside it -- the same role tab_bar's own background
    // below plays in narrow mode.
    Rectangle
    {
      Layout.fillHeight: true
      Layout.preferredWidth: shell.railWidth
      visible: shell.usesRail
      color: theme.headerColor

      Rectangle
      {
        width: 1
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        color: theme.dividerColor
      }

      Column
      {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        // The rail Rectangle itself fills the full height, so its color
        // already runs under the status bar; only the bee and the tabs
        // move below it.
        anchors.topMargin: 12 + parent.SafeArea.margins.top
        // None between the tabs: each is already as tall as a tap needs
        // (NavTab), the gap the eye sees is inside it.
        spacing: 0

        // The bee, as the rail's own masthead -- the one place the
        // full-color logo appears inside the app's chrome.
        Image
        {
          anchors.horizontalCenter: parent.horizontalCenter
          width: 40
          height: 40
          source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
          sourceSize: Qt.size( 40 * Screen.devicePixelRatio, 40 * Screen.devicePixelRatio )
          fillMode: Image.PreserveAspectFit
          visible: shell.railShowsBee // the first to give up its place in a low window
        }

        Item { width: 1; height: 16; visible: shell.railShowsBee }

        Repeater
        {
          model: shell.screens.slice( 0, shell.usersTabIndex + 1 )
          delegate: rail_tab_component
        }

        RailAside
        {
          id: rail_archive_tab
          objectName: "railArchive"
          key: "archive"
          visible: sideBar.archiveShown
          //: A title: the noun, the list of archived chats.
          text: qsTr( "Archive" )
          icon.source: IconSource.source( "archive", theme.platform )
          badgeCount: chatListModel.archivedUnreadCount
        }

        RailAside
        {
          id: rail_beep_tab
          objectName: "railBeep"
          key: "beep"
          visible: sideBar.beepShown
          text: appController.defaultChatTitleWithAudience
          readonly property var chat: chatListModel.hasDefaultChat ? chatListModel.defaultChatAsMap() : ( {} )
          // The shape it has in the list, **in the bar's own colours**: its amber alone, with no name beside it, is too pale on a light bar.
          icon.source: IconSource.source( "beep", theme.platform )
          badgeCount: chatListModel.defaultChatUnreadCount

          TapHandler
          {
            acceptedButtons: Qt.RightButton
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus // a touchscreen's tap is no right click
            onTapped: function( event_point ) { rail_beep_menu.openFor( rail_beep_tab, event_point.position.x, event_point.position.y, rail_beep_tab.chat.chatId, true ) }
          }

          ChatRowMenu { id: rail_beep_menu }
        }

        Repeater
        {
          model: shell.screens.slice( shell.usersTabIndex + 1 ).filter( tab => tab.foot !== true )
          delegate: rail_tab_component
        }
      }

      // The rail's foot: the tabs marked foot (Settings above You), anchored
      // to the bottom over the safe area, as WhatsApp Desktop's.
      Column
      {
        objectName: "railFoot"
        // A phone on its side with its keyboard open: no room for both, and the tabs above stay clear of these.
        visible: !formFactor.isTouch || shell.railHeight >= 24 + shell.screens.length * theme.touchTargetSize
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12 + parent.SafeArea.margins.bottom
        spacing: 0 // as the top column's

        Repeater
        {
          model: shell.screens.filter( tab => tab.foot === true )
          delegate: rail_tab_component
        }
      }

      // The same NavTab the bottom TabBar uses, icon-only here (72px
      // can't fit a translated label) -- a TabButton outside a TabBar
      // is just a checkable button, so checked/onClicked are wired to
      // tab_bar.currentIndex by hand.
      Component
      {
        id: rail_tab_component

        NavTab
        {
          required property var modelData
          readonly property int tabIndex: shell.tabIndex( modelData.key )
          width: parent ? parent.width : implicitWidth
          text: modelData.title // plain: the app's own tab titles
          showLabel: false
          icon.source: modelData.isAvatarTab ? shell.localAvatarIconSource : IconSource.source( checked ? modelData.iconSelected : modelData.icon, theme.platform ) // filled while selected
          tintIcon: !modelData.isAvatarTab
          checked: tabIndex === tab_bar.currentIndex && shell.asideOpen.length === 0
          onClicked: shell.chooseTab( tabIndex, tabIndex === tab_bar.currentIndex )
          badgeCount: shell.tabBadgeCount( tabIndex )
          badgeCountPhrase: shell.tabBadgeCountPhrase( tabIndex )
          badgeColor: shell.tabBadgeColor( tabIndex )
          badgeTextColor: shell.tabBadgeTextColor( tabIndex )
        }
      }
    }

    ColumnLayout
    {
      id: top_bars_column
      Layout.fillWidth: true
      Layout.fillHeight: true
      spacing: 0

      // The bars on top, over every tab: the live ones (a share, a call, a
      // mini app, a ring), the states (TopBanner.qml, and the firewall's and
      // Bluetooth's NoticeBar), the notices. Each bar says whether it is
      // wanted -- its own condition, told by the TopBarWish before it -- and
      // SmartTopBars (topBars) decides what shows: every live bar, the most
      // serious state with a "+N" chip for the others, the first notice. So
      // the top never covers the screen below, however many states and
      // notices come at once. Each one shown takes the top inset only while
      // it is the topmost (its own SafeArea reads zero below another), and
      // with none shown the ScreenHeader below takes it. A state belongs
      // here, not in one screen: on Chats alone it went unseen from the other
      // three tabs.

      // A state come in force behind the one shown, folded out of sight:
      // said once by its own words, through the state shown, so a screen
      // reader's user learns what a sighted one sees in the number growing.
      Connections
      {
        target: topBars
        function onStateFolded( bar )
        {
          const folded = top_bars_column.children.find( function( item ) { return item.objectName === bar } )
          const shown = top_bars_column.children.find( function( item ) { return item.objectName === topBars.shownState } )
          if( folded && shown )
            shown.Accessible.announce( folded.Accessible.name, Accessible.Polite )
        }
      }

      TopBarWish
      {
        bar: "sharingBar"
        wanted: sharing_bar.wanted
      }

      // This side shares its screen: with whom, and Stop sharing -- before
      // everything else, while it lasts: what is seen must never be hidden
      // by another bar. ScreenSharingBar decides.
      SharingBar
      {
        id: sharing_bar
        objectName: "sharingBar"
        readonly property bool wanted: screenSharingBar.share.sessionId !== undefined
        visible: topBars.shownBars.includes( objectName )
        share: screenSharingBar.share
        onStopped: screenSharingBar.stop()
        onOptionToggled: ( option_id, on ) => screenSharingBar.setOption( option_id, on )
      }

      TopBarWish
      {
        bar: "inCallBar"
        wanted: in_call_bar.wanted
      }

      // A session of a mode that rings, running here: Mute, who and how
      // long, Hang up -- first, while it lasts. LiveSessionBar decides.
      InCallBar
      {
        id: in_call_bar
        objectName: "inCallBar"
        readonly property bool wanted: liveSessionBar.session.sessionId !== undefined
        visible: topBars.shownBars.includes( objectName )
        session: liveSessionBar.session
        onMuteToggled: liveSessionBar.toggleMute()
        onHungUp: liveSessionBar.hangUp()
        onOpened: pluginController.requestOpenSession( liveSessionBar.session.sessionId )
      }

      TopBarWish
      {
        bar: "miniAppSessionBar"
        wanted: mini_app_session_bar.wanted
      }

      // A phone's live mini app running here while no mini app is in front -- its own screen or another's, whose
      // header says enough: a tap shows it again, as it was.
      MiniAppSessionBar
      {
        id: mini_app_session_bar
        readonly property var parked: shell.miniAppViewHosts.find( function( h ) { return !h.onScreen } ) ?? null
        objectName: "miniAppSessionBar"
        readonly property bool wanted: parked !== null && !shell.miniAppViewHosts.some( function( h ) { return h.onScreen } )
        visible: topBars.shownBars.includes( objectName )
        gameName: parked ? parked.gameName : ""
        waitingFor: parked ? ( parked.waitingFor ?? [] ) : []
        iconSource: parked ? ( pluginController.plugins.find( function( p ) { return p.id === parked.pluginId } )?.iconUrl ?? "" ) : ""
        onClicked: pluginController.requestOpenSession( parked.sessionId )
      }

      TopBarWish
      {
        bar: "incomingRingStrip"
        wanted: incoming_ring_strip.wanted
      }

      // A mode that rings, before every state: someone rings here (Answer,
      // Decline), and this side's own ring (Cancel, then what became of
      // it). RingController decides what shows and says; these draw it.
      RingStrip
      {
        id: incoming_ring_strip
        objectName: "incomingRingStrip"
        readonly property bool wanted: ringController.ringStripShown // a phone's is the page over everything below
        visible: topBars.shownBars.includes( objectName )
        announced: !ringController.ringWindowShown // the ring window says it then: one announcement a ring
        incoming: true
        userId: ringController.ringing.callerId || 0
        displayName: ringController.ringing.callerName || ""
        colorHex: ringController.ringing.colorHex || ""
        avatarVersion: ringController.ringing.avatarVersion || 0
        iconName: ringController.ringing.iconName || ""
        text: ringController.ringing.text || ""
        onAnswered: ringController.answer( true )
        onCancelled: ringController.answer( false )
      }

      TopBarWish
      {
        bar: "callingStrip"
        wanted: calling_strip.wanted
      }

      RingStrip
      {
        id: calling_strip
        objectName: "callingStrip"
        readonly property bool wanted: ringController.calling.sessionId !== undefined
        visible: topBars.shownBars.includes( objectName )
        userId: ringController.calling.otherId || 0
        displayName: ringController.calling.otherName || ""
        colorHex: ringController.calling.colorHex || ""
        avatarVersion: ringController.calling.avatarVersion || 0
        text: ringController.calling.text || ""
        cancellable: ringController.calling.canCancel === true
        onCancelled: ringController.cancelCalling()
      }

      TopBarWish
      {
        bar: "identityInUseBanner"
        wanted: identity_in_use_banner.wanted
      }

      // Another installation presents this profile under another key: most
      // often the same person on another PC or a cloned image, sometimes
      // someone pretending to be them -- worded as a profile left open, not
      // as a theft. **Critical, a state**: red, no Close; it stays while
      // Core still sees the other installation and ends once it has not been
      // seen for its lease (or with a separate identity, which restarts).
      // The same words are the system's notice while the window is behind
      // (the controller decides), taken back when it ends.
      NoticeBar
      {
        id: identity_in_use_banner
        objectName: "identityInUseBanner"
        readonly property bool wanted: appController.identityInUsePlace.length > 0
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        critical: true
        topInset: identity_in_use_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: identity_in_use_banner.title + ". " + identity_in_use_banner.text
        onVisibleChanged:
        {
          if( visible )
            identity_in_use_banner.Accessible.announce( identity_in_use_banner.Accessible.name, Accessible.Assertive )
          Qt.callLater( identity_in_use_banner.tellTheSystem )
        }
        //: Here the profile is the same thing as the identity.
        title: qsTr( "Your profile is open on another device" )
        // A copy of this installation (a restored backup, a copied folder) shares the key: it is told to quit one.
        text: appController.identityInUseIsCopy
              //: A copy of this installation, with the same profile and key, is running on another device at the same time.
              ? qsTr( "BeeBEEP is open with your profile on another device too. Quit BeeBEEP on the one you no longer use." )
              : qsTr( "BeeBEEP on another device (%1) is using your profile with a different security key. If it is you, keep BeeBEEP open on one device at a time; if it is not, tell whoever manages your network." ).arg( appController.identityInUsePlace )

        // After the bindings settle (the title and the text follow the place on the same signal); a flicker asks once.
        function tellTheSystem()
        {
          if( identity_in_use_banner.visible )
            notificationController.notifyApp( "identityInUse", identity_in_use_banner.title, identity_in_use_banner.text )
          else
            notificationController.withdrawApp( "identityInUse" )
        }

        ActionButton
        {
          objectName: "useSeparateIdentityButton"
          // Wherever the application can start again by itself: the computers and Android, never iOS.
          visible: appController.separateIdentityOffered
          //: Here the identity is the same thing as the profile.
          text: shell.onPhoneOrTablet ? qsTr( "Use a separate identity on this device" ) : qsTr( "Use a separate identity on this computer" )
          onClicked: separate_identity_dialog.open()
        }
      }

      TopBarWish
      {
        bar: "networkStartBanner"
        wanted: network_start_banner.wanted
      }

      // BeeBEEP's own network did not start, the system's being fine: said
      // with its cause, since nothing else on screen would tell. Never a
      // fallback to an open network: the password's keys missing, or the
      // password itself unreadable in the keyring or not stored, means none.
      // Short of memory for the keys, the start is tried again by itself.
      // Not stored, the tap opens Settings > Office, where it is typed again.
      // The discovery port held by another program is the one case with the
      // network up: links by address still work, so the tap opens Find users,
      // whose "Add by address" is the way left; it clears by itself
      // when the port is free.
      TopBanner
      {
        id: network_start_banner
        objectName: "networkStartBanner"
        readonly property bool wanted: appController.networkStartProblem.length > 0
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        iconName: "alert"
        text: appController.networkStartProblem === "discoveryPortBusy"
          ? qsTr( "Another program is using UDP port %1, so %2 cannot find people on this network by itself, nor be found. Add them with \"Add by address\"." ).arg( appController.networkStartProblemPort ).arg( Qt.application.name )
          : appController.networkStartProblem === "passwordKeys"
          ? qsTr( "Not connected: the encryption library failed while applying the network password. Restart BeeBEEP; if it happens again, report the problem." )
          : appController.networkStartProblem === "passwordKeysMemory"
          ? qsTr( "Not connected yet: there is not enough free memory to apply the network password. BeeBEEP tries again by itself." )
          : appController.networkStartProblem === "passwordUnreadable"
            ? qsTr( "Not connected: %1 could not read the network password from the keyring. Unlock the keyring (or allow %1 to use it), then restart %1." ).arg( Qt.application.name )
            : appController.networkStartProblem === "passwordMissing"
              ? qsTr( "Not connected: the network password is not stored on this device. Type it again in Settings > Office." )
              : qsTr( "Not connected: BeeBEEP could not open a network port, so nobody can find you. Restart BeeBEEP." )
        clickable: appController.networkStartProblem === "passwordMissing" || appController.networkStartProblem === "discoveryPortBusy"
        onActivated:
        {
          if( appController.networkStartProblem === "discoveryPortBusy" )
            shell.showScreen( "users/add", {} )
          else
            shell.showOfficeSettings()
        }
      }

      TopBarWish
      {
        bar: "offlineBanner"
        wanted: offline_banner.wanted
      }

      TopBanner
      {
        id: offline_banner
        objectName: "offlineBanner"
        readonly property bool wanted: !appController.isOnline
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        text: qsTr( "Offline: no usable network connection" )
      }

      TopBarWish
      {
        bar: "dataFolderBanner"
        wanted: data_folder_banner.wanted
      }

      // Checked at the start: while it lasts nothing may be saved. Nothing
      // in BeeBEEP can give the folder back its permissions, so it only
      // says it, naming the folder on a second line.
      TopBanner
      {
        id: data_folder_banner
        objectName: "dataFolderBanner"
        readonly property bool wanted: appController.dataFolderUnwritable
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        iconName: "alert"
        text: qsTr( "Cannot write to the data folder: your data may not be saved" )
        detail: appController.dataFolder
      }

      TopBarWish
      {
        bar: "settingsFileBanner"
        wanted: settings_file_banner.wanted
      }

      // The settings file is read-only in a folder that can be written: a
      // changed setting shows as changed and is gone at the next start.
      // Looked at every half a minute, so it goes once the file is fixed.
      TopBanner
      {
        id: settings_file_banner
        objectName: "settingsFileBanner"
        readonly property bool wanted: appController.settingsFileUnwritable
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        iconName: "alert"
        //: A banner on top: the settings file (%1, as the system writes it) cannot be written, so changed settings are lost at the next start.
        text: qsTr( "Your settings cannot be saved: %1 is read-only." ).arg( appController.settingsFile )
      }

      TopBarWish
      {
        bar: "databasePasswordBanner"
        wanted: database_password_banner.wanted
      }

      // The database password could not be saved in the keyring, so the
      // database stays closed: one under a password nobody kept would be
      // lost at the next start. A store in a file there is the data-folder banner above.
      TopBanner
      {
        id: database_password_banner
        objectName: "databasePasswordBanner"
        readonly property bool wanted: appController.databasePasswordUnsaved
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        iconName: "alert"
        //: The 'database password' is the key BeeBEEP keeps in the keyring, not a password the person typed.
        text: qsTr( "%1 could not save the database password in the keyring and does not open your data. Unlock the keyring (or allow %1 to use it), then restart %1." ).arg( Qt.application.name )
      }

      TopBarWish
      {
        bar: "databasePasswordUnreadableBanner"
        wanted: database_password_unreadable_banner.wanted
      }

      // The keyring would not give the database password (locked, or the
      // prompt declined), so the database stays closed -- never the
      // wrong-password screen, whose "Start fresh" would throw intact data
      // away. A store in a file there is the data-folder banner above.
      TopBanner
      {
        id: database_password_unreadable_banner
        objectName: "databasePasswordUnreadableBanner"
        readonly property bool wanted: appController.databasePasswordUnreadable
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        danger: true
        iconName: "alert"
        //: The 'database password' is the key BeeBEEP keeps in the keyring, not a password the person typed.
        text: qsTr( "%1 could not read the database password from the keyring and does not open your data. Unlock the keyring (or allow %1 to use it), then restart %1." ).arg( Qt.application.name )
      }

      TopBarWish
      {
        bar: "lowDiskBanner"
        wanted: low_disk_banner.wanted
      }

      // While the database holds its writes in memory; "Disk space
      // recovered" is the snackbar's event when it ends.
      TopBanner
      {
        id: low_disk_banner
        objectName: "lowDiskBanner"
        readonly property bool wanted: appController.lowDiskSpace
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        iconName: "alert"
        // Past the hold's bound for the user's own messages, it says what is lost: never silently.
        text: appController.lowDiskOwnMessagesLost
              ? qsTr( "Low disk space: some of your messages could not be kept. Free some space now." )
              : qsTr( "Low disk space: new messages are kept in memory until space is freed" )
      }

      TopBarWish
      {
        bar: "cacheUnavailableBanner"
        wanted: cache_unavailable_banner.wanted
      }

      // The file of the voice notes and the pictures' previews did not open
      // beside the messages' database: every voice note ends "Failed" and no
      // preview is kept, while the messages work. Said on top, so in sight
      // over an open chat too, where the "Failed" is seen. The least serious
      // look: nothing is lost that was kept, and it leads nowhere -- the
      // person frees space or fixes the folder and restarts.
      NoticeBar
      {
        id: cache_unavailable_banner
        objectName: "cacheUnavailableBanner"
        readonly property bool wanted: appController.cacheUnavailable
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        topInset: cache_unavailable_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: cache_unavailable_banner.text
        onVisibleChanged: if( visible ) cache_unavailable_banner.Accessible.announce( cache_unavailable_banner.Accessible.name, Accessible.Polite )
        iconName: "alert"
        text: qsTr( "Voice messages and picture previews cannot be saved right now. Messages still work. Check the free space and the data folder, then restart %1." ).arg( Qt.application.name )
      }

      TopBarWish
      {
        bar: "localNetworkBanner"
        wanted: local_network_banner.wanted
      }

      // The system refuses every discovery write as unreachable while the
      // interfaces are up: on macOS the Local Network permission refused,
      // so BeeBEEP sees nobody and nobody says why. A state, said while it
      // lasts (gone at the first write that goes), with its one way out:
      // the system's page where BeeBEEP is allowed again. macOS only for
      // now -- appController says it only where that page opens.
      NoticeBar
      {
        id: local_network_banner
        objectName: "localNetworkBanner"
        readonly property bool wanted: appController.localNetworkBarShown
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        warning: true
        topInset: local_network_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: local_network_banner.text
        onVisibleChanged: if( visible ) local_network_banner.Accessible.announce( local_network_banner.Accessible.name, Accessible.Polite )
        iconName: "alert"
        //: The operating system's own words: use what that system shows in this language.
        text: qsTr( "%1 cannot reach this network. If macOS asked and was refused, allow %1 in System Settings > Privacy & Security > Local Network." ).arg( Qt.application.name )

        ActionButton
        {
          objectName: "localNetworkSettingsButton"
          kind: "filled"
          iconName: "settings"
          text: qsTr( "Settings" )
          onClicked: appController.openLocalNetworkSettings()
        }
      }

      TopBarWish
      {
        bar: "connectionProblemsBanner"
        wanted: connection_problems_banner.wanted
      }

      // Our own side of a network stopped hearing anyone: a peer owing an
      // answer went silent, nothing else was read there since, and the
      // witnesses asked did not answer either. Queued messages wait for it
      // to end. Settings > Network is where the person can look further.
      TopBanner
      {
        id: connection_problems_banner
        objectName: "connectionProblemsBanner"
        readonly property bool wanted: appController.connectionProblems
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        iconName: "alert"
        text: qsTr( "Connection problems: nobody on this network is answering; messages wait to be sent" )
        clickable: true
        onActivated: shell.showNetworkSettings()
      }

      TopBarWish
      {
        bar: "firewallBanner"
        wanted: firewall_banner.wanted
      }

      // What Windows' firewall does to BeeBEEP, read from Windows itself
      // (SmartFirewallJudge): a certain block, another security program, or
      // an administrator's policy. One line, as the other states: it opens
      // Settings > Network at the firewall's card, which holds the whole
      // explanation and the window that fixes it -- the guidance in one
      // place. **Its cross is FirewallNotice's, not topBars'**: closed, it
      // stays away while the verdict lasts in this run; Settings > Network's
      // switch hides it for that verdict across starts or brings it back,
      // and the card says the problem meanwhile. **Not over the first-contact
      // panel**, which says the same with its own timing (the Users tab, its
      // list empty): said once on a screen -- the reason its cross cannot be
      // topBars', whose wish ends with the panel's coming.
      TopBanner
      {
        id: firewall_banner
        objectName: "firewallBanner"
        readonly property string verdict: typeof firewallNotice !== "undefined" ? firewallNotice.verdict : ""
        readonly property bool panelSaysIt: tab_bar.currentIndex === shell.usersTabIndex && userListModel.count === 0
        readonly property bool wanted: typeof firewallNotice !== "undefined" && firewallNotice.due && !panelSaysIt
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: firewallNotice.close()
        iconName: "alert"
        text:
        {
          switch( verdict )
          {
          case "blocked":
            //: One line on top of the window; a tap opens Settings > Network, which explains. Windows Firewall is the operating system's own name: use what that system shows in this language.
            return qsTr( "Windows Firewall blocks incoming connections" )
          case "thirdParty":
            //: One line on top of the window; a tap opens Settings > Network, which explains.
            return qsTr( "Another security program may be keeping other devices from connecting" )
          case "policy":
            //: One line on top of the window; a tap opens Settings > Network, which explains.
            return qsTr( "The administrator's firewall may be keeping other devices from connecting" )
          }
          return ""
        }
        clickable: true
        onActivated: shell.showFirewallSettings()
      }

      TopBarWish
      {
        bar: "bluetoothBanner"
        wanted: bluetooth_banner.wanted
      }

      // Bluetooth cannot search -- refused, switched off, location off, the
      // password's keys --, its switch on: a lasting state, said while it
      // lasts with its ways out -- the system's settings where they undo it,
      // the system's own question to turn Bluetooth on (Android), a try
      // again for a refusal of no known cause -- and "Don't use Bluetooth",
      // BeeBEEP's own switch off, never the system's (WhatsApp's "Settings"
      // beside "Not now").
      NoticeBar
      {
        id: bluetooth_banner
        objectName: "bluetoothBanner"
        readonly property bool wanted: appController.bluetoothBarShown
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        warning: true
        topInset: bluetooth_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: bluetooth_banner.text
        onVisibleChanged: if( visible ) bluetooth_banner.Accessible.announce( bluetooth_banner.Accessible.name, Accessible.Polite )
        iconName: "bluetooth"
        text: appController.bluetoothBarText

        ActionButton
        {
          objectName: "bluetoothSettingsButton"
          visible: appController.bluetoothBarOpensSettings
          kind: "filled"
          iconName: "settings"
          text: qsTr( "Settings" )
          onClicked: appController.openBluetoothSettings()
        }

        ActionButton
        {
          objectName: "bluetoothTurnOnButton"
          visible: appController.bluetoothBarTurnsOn
          kind: "filled"
          iconName: "bluetooth"
          text: qsTr( "Turn on" )
          Accessible.name: qsTr( "Turn on Bluetooth" )
          onClicked: appController.turnOnBluetooth()
        }

        ActionButton
        {
          objectName: "bluetoothTryAgainButton"
          visible: appController.bluetoothBarTriesAgain
          kind: "filled"
          text: qsTr( "Try again" )
          onClicked: appController.tryBluetoothAgain()
        }

        ActionButton
        {
          objectName: "bluetoothTurnOffButton"
          text: qsTr( "Don't use Bluetooth" )
          onClicked:
          {
            appController.stopUsingBluetooth()
            //: After the Bluetooth bar's "Don't use Bluetooth", which turned off the "Use Bluetooth" switch, in Settings > Network. Three lines at most on a phone.
            shell.showSnackbar( qsTr( "BeeBEEP no longer uses Bluetooth. You can turn it on again in Settings > Network." ), 5000 )
          }
        }
      }

      TopBarWish
      {
        bar: "legacyOwnProfileBanner"
        wanted: legacy_own_profile_banner.wanted
      }

      // A BeeBEEP 5.x open with this person's own profile, here or on another
      // computer of the network: colleagues see one person with two links
      // and a message may reach the wrong one. Once per run, from its first
      // call; closed, it stays closed until the next start. Nothing to open:
      // what to do is in its words.
      TopBanner
      {
        id: legacy_own_profile_banner
        objectName: "legacyOwnProfileBanner"
        readonly property bool wanted: appController.legacyOwnProfileSeen
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        iconName: "alert"
        //: Banner title: the old BeeBEEP 5.x is running with the same profile (account) as this BeeBEEP.
        text: qsTr( "BeeBEEP 5.x - Open with your profile" )
        detailWraps: true
        //: Banner detail under "BeeBEEP 5.x - Open with your profile".
        detail: qsTr( "BeeBEEP 5.x is open with your profile, on this computer or on the network: some things may not work. Close BeeBEEP 5.x, or use it with a different profile." )
      }

      TopBarWish
      {
        bar: "firstKeysBanner"
        wanted: first_keys_banner.wanted
      }

      // 5.x colleagues who moved to the new BeeBEEP, their first key waiting
      // for the person: what is written to them waits too. Every tab, while
      // one waits -- the person may never open that chat. It opens the review.
      TopBanner
      {
        id: first_keys_banner
        objectName: "firstKeysBanner"
        readonly property bool wanted: firstKeyReviewController.count > 0
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        iconName: "shield"
        text: firstKeyReviewController.count === 1
          //: %1 is a colleague's name: they moved from BeeBEEP 5.x to the new BeeBEEP.
          ? qsTr( "%1 moved to the new BeeBEEP: confirm it is really %1" ).arg( firstKeyReviewController.firstName )
          //: %n is how many colleagues moved from BeeBEEP 5.x to the new BeeBEEP.
          : qsTr( "%n colleague(s) moved to the new BeeBEEP: confirm each one", "", firstKeyReviewController.count )
        clickable: true
        onActivated: shell.showFirstKeyReview()
      }

      TopBarWish
      {
        bar: "clockBanner"
        wanted: clock_banner.wanted
      }

      // The system clock is below what BeeBEEP knows for more than a day:
      // before this build was made (certain), or before what it last stored
      // (behind now, or ahead then). Never blocking -- everything keeps
      // working on BeeBEEP's own time; the page says which and offers the
      // answers.
      TopBanner
      {
        id: clock_banner
        objectName: "clockBanner"
        readonly property bool wanted: appController.clockLooksWrong
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        iconName: "clock"
        text: qsTr( "Your device's clock looks wrong" )
        detail: qsTr( "It says %1" ).arg( appController.clockSystemDateText )
        clickable: true
        onActivated: shell.showClock()
      }

      TopBarWish
      {
        bar: "consoleBanner"
        wanted: console_banner.wanted
      }

      // While a program is connected to the console, whoever started it. True
      // to the power: "controlling" once a program may act (user or above),
      // "watching" while every one only reads or has not authenticated yet.
      // It opens Settings > Console; it never shows on Android or iOS, where
      // no console exists.
      TopBanner
      {
        id: console_banner
        objectName: "consoleBanner"
        // Hidden only by a debug connection taking the screenshots (gui_set_console_banner).
        readonly property bool wanted: consoleController.bannerText.length > 0 && !consoleGuiController.consoleBannerHidden
        visible: topBars.shownBars.includes( objectName )
        moreStates: shell.moreStatesBeside( objectName )
        closable: true
        onClosed: topBars.close( objectName )
        text: consoleController.bannerText
        clickable: true
        onActivated: shell.showConsoleSettings()
      }

      TopBarWish
      {
        bar: "dataFolderNotPrivateNotice"
        wanted: data_folder_not_private_notice.wanted
      }

      // The data folder could not be closed to the computer's other users
      // (FAT, exFAT, a network share keep their own permissions): said once
      // per folder, closed by the person -- the place may be their own
      // choice, a stick they carry, and nothing in BeeBEEP can change it
      // (DataFolderPrivacyNotice).
      NoticeBar
      {
        id: data_folder_not_private_notice
        objectName: "dataFolderNotPrivateNotice"
        readonly property bool wanted: typeof dataFolderPrivacyNotice !== "undefined" && dataFolderPrivacyNotice.due
        visible: topBars.shownBars.includes( objectName )
        warning: true
        topInset: data_folder_not_private_notice.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: data_folder_not_private_notice.title + ". " + data_folder_not_private_notice.text
        onVisibleChanged: if( visible ) data_folder_not_private_notice.Accessible.announce( data_folder_not_private_notice.Accessible.name, Accessible.Polite )
        iconName: "alert"
        // The folder's path names which one: the words stay the same whatever it is.
        title: typeof dataFolderPrivacyNotice !== "undefined" ? dataFolderPrivacyNotice.folder : ""
        // A portable copy keeps its key with its data: that says more than the folder's privacy, so it is said in its place.
        text: typeof dataFolderPrivacyNotice !== "undefined" && dataFolderPrivacyNotice.keyKeptWithData
              ? qsTr( "This portable copy keeps its key with its data: whoever copies this folder can read your messages." )
              : qsTr( "This folder cannot be made private: other users of this computer may be able to read it." )

        acknowledgeable: true
        onAcknowledged: dataFolderPrivacyNotice.close()
      }

      TopBarWish
      {
        bar: "keyringAbsentNotice"
        wanted: keyring_absent_notice.wanted
      }

      // No keyring on this computer: the key to the data is in the settings
      // file, so a copy of the data folder opens everything. Once per start,
      // never again once closed with the box ticked; Settings > Security
      // keeps the same words and the switch that undoes it (KeyringAbsentNotice).
      NoticeBar
      {
        id: keyring_absent_notice
        objectName: "keyringAbsentNotice"
        readonly property bool wanted: typeof keyringAbsentNotice !== "undefined" && keyringAbsentNotice.due
        visible: topBars.shownBars.includes( objectName )
        warning: true
        topInset: keyring_absent_notice.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: keyring_absent_notice.title + ". " + keyring_absent_notice.text
        onVisibleChanged: if( visible ) keyring_absent_notice.Accessible.announce( keyring_absent_notice.Accessible.name, Accessible.Polite )
        iconName: "lock"
        // The folder's path names whose data it is, as the privacy notice's title: no words of its own.
        title: typeof dataFolderPrivacyNotice !== "undefined" ? dataFolderPrivacyNotice.folder : ""
        text: typeof keyringAbsentNotice !== "undefined" ? keyringAbsentNotice.text : ""

        options: CheckBox
        {
          id: keyring_absent_hide_box
          objectName: "keyringAbsentHideBox"
          text: qsTr( "Don't show this again" )
          activeFocusOnTab: true
          // The whole row, box and words, is the target, at least a finger high.
          Layout.minimumHeight: theme.touchTargetSize
          // The style draws the label from the palette, not the theme: the bar's own text colour, legible in both.
          palette.windowText: theme.textPrimaryColor
          palette.text: theme.textPrimaryColor
        }

        acknowledgeable: true
        onAcknowledged: keyringAbsentNotice.close( keyring_absent_hide_box.checked )
      }

      TopBarWish
      {
        bar: "crashNoticeBanner"
        wanted: crash_notice_banner.wanted
      }

      // The last run did not end: once, at the start that found it. "Closed unexpectedly", never "crashed": a power cut reads
      // the same. Send makes one file and opens a mail, Not now leaves the report in Settings > Help; nothing leaves by itself.
      NoticeBar
      {
        id: crash_notice_banner
        objectName: "crashNoticeBanner"
        readonly property bool wanted: crashReportController.noticeShown && !shell.crashReportInFront()
        visible: topBars.shownBars.includes( objectName )
        topInset: crash_notice_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: crash_notice_banner.text
        onVisibleChanged: if( visible ) crash_notice_banner.Accessible.announce( crash_notice_banner.Accessible.name, Accessible.Polite )
        iconName: "alert"
        //: The bar on top after a run that did not end; %1 is the application's name.
        text: qsTr( "%1 closed unexpectedly last time. Do you want to tell us what happened?" ).arg( Qt.application.name )

        ActionButton
        {
          objectName: "crashNoticeSend"
          kind: "filled"
          iconName: "send"
          text: qsTr( "Send" )
          // With a snapshot the question is the report's own screen's: the box is there, and it asks before anything is made.
          onClicked:
          {
            if( crashReportController.noticeHasSnapshot )
              shell.openScreen( "settings/help/crashReport", {} )
            else
              crashReportController.sendNoticeReport()
          }
        }

        ActionButton
        {
          objectName: "crashNoticeNotNow"
          text: qsTr( "Not now" )
          onClicked: crashReportController.dismissNotice()
        }
      }

      TopBarWish
      {
        bar: "legacyImportOffer"
        wanted: legacy_import_offer.wanted
      }

      // A first start that asked nothing (the administrator's rc) found an
      // old BeeBEEP 5.x: its contacts and groups never come in silence. At
      // every start until one of the two is pressed; after a no, the import
      // is in the menu and in Settings.
      NoticeBar
      {
        id: legacy_import_offer
        objectName: "legacyImportOffer"
        readonly property bool wanted: legacyImportController.offerShown
        visible: topBars.shownBars.includes( objectName )
        topInset: legacy_import_offer.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: legacy_import_offer.text
        onVisibleChanged: if( visible ) legacy_import_offer.Accessible.announce( legacy_import_offer.Accessible.name, Accessible.Polite )
        iconName: "arrow-down"
        text: qsTranslate( "FirstRunScreen", "BeeBEEP %1 is on this computer. Bring its contacts and groups here?" ).arg( legacyImportController.programVersion )

        ActionButton
        {
          objectName: "legacyImportOfferAccept"
          kind: "filled"
          //: Brings the contacts and groups of the old BeeBEEP 5.x here.
          text: qsTr( "Import" )
          onClicked: legacyImportController.acceptOffer()
        }

        ActionButton
        {
          objectName: "legacyImportOfferDecline"
          //: Beside "Import": the contacts and groups of the old BeeBEEP 5.x stay there, and it is not asked again.
          text: qsTr( "Don't import" )
          onClicked: legacyImportController.declineOffer()
        }
      }

      TopBarWish
      {
        bar: "legacyPeersBanner"
        wanted: legacy_peers_banner.wanted
      }

      // BeeBEEP 5.x users came on the network: an invitation to update every
      // BeeBEEP to 6, never a reason to stop talking to them. Once per start,
      // never again once closed with the box ticked (LegacyPeersNotice).
      NoticeBar
      {
        id: legacy_peers_banner
        objectName: "legacyPeersBanner"
        readonly property bool wanted: typeof legacyPeersNotice !== "undefined" && legacyPeersNotice.due
        visible: topBars.shownBars.includes( objectName )
        warning: true
        topInset: legacy_peers_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: legacy_peers_banner.title + ". " + legacy_peers_banner.text
        onVisibleChanged:
        {
          if( visible )
            legacy_peers_banner.Accessible.announce( legacy_peers_banner.Accessible.name, Accessible.Polite )
        }
        iconName: "alert"
        title: qsTr( "BeeBEEP 5.x - Users on this network" )
        // The same words as Settings > Network's row while 5.x users are on the network.
        text: qsTr( "Some people on this network still use BeeBEEP 5.x, which is less secure. Update every BeeBEEP on this network as soon as you can." )

        options: CheckBox
        {
          id: legacy_peers_hide_box
          objectName: "legacyPeersHideBox"
          text: qsTr( "Don't show this again" )
          activeFocusOnTab: true
          // The whole row, box and words, is the target, at least a finger high.
          Layout.minimumHeight: theme.touchTargetSize
          // The style draws the label from the palette, not the theme: the bar's own text colour, legible in both.
          palette.windowText: theme.textPrimaryColor
          palette.text: theme.textPrimaryColor
        }

        acknowledgeable: true
        onAcknowledged: legacyPeersNotice.close( legacy_peers_hide_box.checked )
      }

      TopBarWish
      {
        bar: "legacyRcNotice"
        wanted: legacy_rc_notice.wanted
      }

      // The administrator's beebeep.rc is a 5.x one setting an option this
      // version does not use: OK holds until the file changes
      // (LegacyRcNotice); Settings > Help keeps saying it meanwhile.
      NoticeBar
      {
        id: legacy_rc_notice
        objectName: "legacyRcNotice"
        readonly property bool wanted: typeof legacyRcNotice !== "undefined" && legacyRcNotice.due
        visible: topBars.shownBars.includes( objectName )
        topInset: legacy_rc_notice.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: legacy_rc_notice.title + ". " + legacy_rc_notice.text
        onVisibleChanged: if( visible ) legacy_rc_notice.Accessible.announce( legacy_rc_notice.Accessible.name, Accessible.Polite )
        iconName: "info"
        //: The notice on top when the administrator's beebeep.rc, written for BeeBEEP 5.x, sets options this version does not use. Also Settings > Help's row.
        title: qsTr( "The configuration in beebeep.rc is not up to date" )
        text: qsTr( "Some options in this computer's beebeep.rc are not used by this version of BeeBEEP. Your administrator can update it." )

        acknowledgeable: true
        onAcknowledged: legacyRcNotice.close()
      }

      TopBarWish
      {
        bar: "newerVersionBanner"
        wanted: newer_version_banner.wanted
      }

      // A newer BeeBEEP is out (the signed file the check reads): the least
      // serious state, last. Quiet, never a dialog, as WhatsApp Desktop's
      // and Telegram Desktop's: Download opens the page in the browser, Not
      // now hides it until a later version. Settings > About keeps saying it.
      NoticeBar
      {
        id: newer_version_banner
        objectName: "newerVersionBanner"
        readonly property bool wanted: appController.newerVersionBannerShown
        visible: topBars.shownBars.includes( objectName )
        topInset: newer_version_banner.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: newer_version_banner.text
        onVisibleChanged: if( visible ) newer_version_banner.Accessible.announce( newer_version_banner.Accessible.name, Accessible.Polite )
        iconName: "info"
        //: The bar on top when a newer version is out; %1 is the version, e.g. "6.0.1".
        text: qsTr( "BeeBEEP %1 is available" ).arg( appController.newerVersion )

        ActionButton
        {
          objectName: "newerVersionDownload"
          kind: "filled"
          //: Opens the download page of the newer version in the browser.
          text: qsTr( "Download" )
          onClicked: Qt.openUrlExternally( appController.newerVersionPage ) // own: the release page this build names
        }

        ActionButton
        {
          objectName: "newerVersionNotNow"
          //: Hides the bar of a newer version until a later one is out.
          text: qsTr( "Not now" )
          onClicked: appController.dismissNewerVersion()
        }
      }

      TopBarWish
      {
        bar: "betaNotice"
        wanted: beta_notice.wanted
      }

      // A beta (its second number odd): at every start, after the update's
      // bar, until hidden for this version; the next beta says it again
      // (BetaNotice). **Deliberately two buttons, no box**: OK, the
      // notice's own and the default, closes it for the run; the quiet
      // "Don't show this again" hides it for this version. Never during the
      // welcome: the bars are the Shell's, which replaces it.
      NoticeBar
      {
        id: beta_notice
        objectName: "betaNotice"
        readonly property bool wanted: typeof betaNotice !== "undefined" && betaNotice.due
        visible: topBars.shownBars.includes( objectName )
        topInset: beta_notice.SafeArea.margins.top
        contentMaximumWidth: shell.readableWidth
        Accessible.role: Accessible.AlertMessage
        Accessible.name: beta_notice.text
        onVisibleChanged: if( visible ) beta_notice.Accessible.announce( beta_notice.Accessible.name, Accessible.Polite )
        iconName: "info"
        text: typeof betaNotice !== "undefined" ? betaNotice.text : ""

        // After OK in the slot, so on its left: read first, pressed second.
        ActionButton
        {
          objectName: "betaNoticeHideButton"
          kind: "text"
          text: qsTr( "Don't show this again" )
          onClicked: betaNotice.close( true )
        }

        acknowledgeable: true
        onAcknowledged: betaNotice.close( false )
      }

      // The tabs' panes, the one shown over the others. A pane is made the
      // first time its tab is shown (or shell.pane() reaches it) and kept for
      // the run, its screens alive while another tab shows: a tab chosen
      // again finds what it was left with.
      Item
      {
        Layout.fillWidth: true
        Layout.fillHeight: true

        Repeater
        {
          id: panes
          model: shell.screens

          Loader
          {
            id: pane_loader
            required property int index
            required property var modelData
            readonly property bool isCurrent: pane_loader.index === tab_bar.currentIndex
            anchors.fill: parent
            active: false // set once, never unset: see shell.pane()
            visible: pane_loader.isCurrent
            onIsCurrentChanged: if( pane_loader.isCurrent ) pane_loader.active = true
            Component.onCompleted: if( pane_loader.isCurrent ) pane_loader.active = true

            sourceComponent: TabPane
            {
              rootSource: Qt.resolvedUrl( pane_loader.modelData.source )
              split: pane_loader.modelData.split === true
              placeholderText: pane_loader.modelData.placeholder || ""
              placeholderSource: pane_loader.modelData.placeholderSource ? Qt.resolvedUrl( pane_loader.modelData.placeholderSource ) : ""
              firstDetailSource: pane_loader.modelData.firstDetail ? Qt.resolvedUrl( pane_loader.modelData.firstDetail ) : ""
              // The open conversation's own tinted ground, as the chat it holds.
              detailColor: pane_loader.index === shell.chatsTabIndex ? theme.chatBackgroundColor : theme.backgroundColor
              masterWidth: shell.masterPaneWidth
              // The window's readable width, unless the tab names a narrower one.
              readableWidth: pane_loader.modelData.readableWidth || shell.readableWidth
              wide: shell.isWide
              current: pane_loader.isCurrent
              onConversationRequested: function( props ) { shell.openConversation( props ) }
              onDoubleClickGuardRequested: function( scene_point ) { shell.guardDoubleClick( scene_point, pane_loader.index ) }
              onDetailRootBackRequested: shell.backFromColumnRoot( pane_loader.item, pane_loader.index )
              detailRootBackChatId: pane_loader.index === shell.chatsTabIndex && shell.chatOriginTab >= 0 ? shell.chatOriginChatId : undefined
              onSettingsSectionRequested: function( source, name ) { shell.showSettingsPage( source, name, "", "" ) }
              onPlaceChangeRequested: function( conversation ) { shell.moveToOwnWindow( conversation ) }
              onOwnWindowRequested: function( chatId ) { shell.openInOwnWindow( chatId ) }
            }
          }
        }
      }

      TabBar
      {
        id: tab_bar
        objectName: "navigationTabBar"
        onCurrentIndexChanged: shell.rememberChatOrigin( shell.chatsTabIndex, undefined ) // any change of tab forgets it
        Layout.fillWidth: true
        // Hidden while a phone's keyboard is up: Main.qml shrinks the
        // content to the keyboard's top edge, and the tabs would otherwise
        // ride above the keyboard, taking room from what is being typed.
        // Hidden too under a page over the list (pageCoversTabs).
        visible: !shell.usesRail && !( ( Qt.platform.os === "android" || Qt.platform.os === "ios" ) && Qt.inputMethod.visible ) && !shell.pageCoversTabs
        // Above the home indicator / gesture handle; the background below
        // fills the whole control, so headerColor still reaches the edge.
        // **Deliberately shell_safe_area's inset, never the bar's own**: the
        // margin of an item grows by what of it hangs under the window's
        // edge. With a notice on top measured before it has a width, the
        // column is taller than the window for a moment; a bar padded by its
        // own margin then grew by what hung out, hung out more, and the
        // window never came to rest.
        bottomPadding: shell_safe_area.SafeArea.margins.bottom
        // NavTab marks the current tab with its own pill: Material's TabBar
        // would add its accent underline under it too, a second marker. The
        // style's ListView gets a highlight that is never drawn -- not none:
        // without one a ListView makes an empty item of its own. A style
        // whose bar is no ListView is left as it is.
        Component.onCompleted:
        {
          if( contentItem.highlight !== undefined )
            contentItem.highlight = no_tab_highlight
        }

        Component
        {
          id: no_tab_highlight
          Item { visible: false }
        }

        background: Rectangle
        {
          color: theme.headerColor

          Rectangle
          {
            height: 1
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            color: theme.dividerColor
          }
        }

        Repeater
        {
          model: shell.screens
          delegate: NavTab
          {
            id: bar_tab
            property bool wasCurrent: false
            text: modelData.title // plain: the app's own tab titles
            showLabel: shell.barShowsLabels
            minimumHeight: Math.max( theme.touchTargetSize, theme.tabBarHeight )
            onPressStarted: bar_tab.wasCurrent = index === tab_bar.currentIndex
            onClicked: shell.chooseTab( index, bar_tab.wasCurrent )
            icon.source: modelData.isAvatarTab ? shell.localAvatarIconSource : IconSource.source( checked ? modelData.iconSelected : modelData.icon, theme.platform ) // filled while selected
            tintIcon: !modelData.isAvatarTab
            // Same badge as the side rail's own NavTab above.
            badgeCount: shell.tabBadgeCount( index )
            badgeCountPhrase: shell.tabBadgeCountPhrase( index )
            badgeColor: shell.tabBadgeColor( index )
            badgeTextColor: shell.tabBadgeTextColor( index )
          }
        }
      }
    }
  }

  // A session's screen on a phone (a call's, a screen share's): a page over
  // everything, the tabs included, as a phone's own call screen; under the
  // ring's page, the last child.
  Loader
  {
    id: full_screen_session_loader
    objectName: "fullScreenSession"
    anchors.fill: parent
    active: shell.fullScreenSessionId.length > 0
    visible: active && !ringController.ringFullScreen
    focus: visible
    sourceComponent: Rectangle
    {
      color: theme.backgroundColor

      // Every touch, click and wheel stops here: the screens under it wait.
      MouseArea
      {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: ( wheel ) => { wheel.accepted = true }
      }

      PluginSessionScreen
      {
        // The header takes the top inset itself (its background to the physical edge), as every screen's.
        anchors.fill: parent
        anchors.bottomMargin: shell_safe_area.SafeArea.margins.bottom
        anchors.leftMargin: shell_safe_area.SafeArea.margins.left
        anchors.rightMargin: shell_safe_area.SafeArea.margins.right
        sessionId: shell.fullScreenSessionId
        onLeaveRequested: shell.fullScreenSessionId = ""
      }
    }
  }

  // A ring on a phone: a page over everything, the tabs included -- the
  // last child, so it lies on top. RingController decides when.
  RingScreen
  {
    id: ring_screen
    objectName: "ringScreen"
    anchors.fill: parent
    visible: ringController.ringFullScreen
    ring: ringController.ringing
    onAnswered: ringController.answer( true )
    onDeclined: ringController.answer( false )
  }

  // "Use a separate identity on this computer": this data folder becomes a new person, its chats kept; BeeBEEP starts again.
  ConfirmDialog
  {
    id: separate_identity_dialog
    objectName: "separateIdentityDialog"
    anchors.centerIn: parent
    width: Math.min( shell.width * 0.9, 360 )
    heading: qsTr( "Use a separate identity?" )
    actions: ConfirmAction
    {
      text: qsTr( "Use a separate identity" )
      onTriggered: appController.useSeparateIdentity()
    }

    PlainLabel
    {
      width: separate_identity_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: shell.onPhoneOrTablet
            ? qsTr( "BeeBEEP will start again as a new person on this device. Your contacts will see a new contact and must add you again or link you to the contact they had. Your chats here stay, but they no longer reach the identity you had." )
            : qsTr( "BeeBEEP will start again as a new person on this computer. Your contacts will see a new contact and must add you again or link you to the contact they had. Your chats here stay, but they no longer reach the identity you had." )
    }
  }

  // The backup's one dialog and one sheet, whichever entry point asks (appActions.backUp): the sheet
  // follows the export to its end, so a second dialog could never start a second export beside it.
  BackupSheet { id: backup_sheet }
  BackupDialog { id: backup_dialog; sheet: backup_sheet }

  // "Restore from a backup file..." from the Shell (appActions.restoreBackup): BeeBEEP starts again to restore.
  RestoreBackupFlow { id: restore_backup_flow; objectName: "restoreBackupFlow" }

  // BeeBEEP's sentence before Android's battery question, once, while
  // batteryExemption.askPending; it waits while the splash, the network
  // question or a ring's page is on screen. Back is Not now.
  BatteryExemptionDialog
  {
    id: battery_exemption_dialog
    objectName: "batteryExemptionDialog"
    readonly property bool due: batteryExemption.askPending && !shell.covered && !ringController.ringFullScreen
    anchors.centerIn: parent
    width: Math.min( shell.width * 0.9, 360 )
    closePolicy: Popup.CloseOnEscape
    onDueChanged: due ? open() : close()
    onRejected: batteryExemption.dismiss()
    Component.onCompleted: if( due ) open()
  }

  // Transient snackbar for appController.notificationReceived() -- the
  // first real consumer of Core::notificationRaised() beyond
  // CoreServices' own placeholder log line. Auto-dismisses; never
  // stacks multiple notifications, a later one simply replaces the text
  // and restarts the timer, matching how a real OS notification banner
  // behaves rather than queuing a backlog of stale ones.
  Connections
  {
    target: appController
    function onNotificationReceived( text ) { shell.showSnackbar( text, 3000 ) }
    function onStartTabChanged() { shell.applyStartTab() }
    function onInactiveUsersRemovedNotice( text ) { shell.showSnackbar( text, 5000 ) }
    function onRemovedFromList( userId, text ) { shell.showSnackbar( text, 5000 ) }
    // Here, not on Settings > Office: leaving that page applies the password, and the answer may come after it is gone.
    function onNetworkPasswordNotSaved()
    {
      //: A snackbar: the network password just typed in Settings > Office was refused by the data folder's store; nothing changed.
      shell.showSnackbar( qsTr( "The network password could not be saved in the data folder. Check the free space and that the folder can be written to, then try again." ), 8000 )
    }
  }

  // A desktop notification/tray click: the chat opens in the Chats tab
  // (openConversation() shows it, whichever tab was showing), looking up
  // title/colorHex/avatarVersion from chatListModel itself since the click
  // only carries a bare chatId. The line on top of an open chat pressed
  // (OtherChatLine.qml) comes here too: with the list in sight its unread
  // badge and its order are the only in-app cue, as on WhatsApp's and
  // Telegram's desktop.
  Connections
  {
    target: notificationController
    // A plugin's notify() while the window is active.
    function onPluginNoticeRequested( text, sessionId ) { shell.showSnackbarFor( pluginController.session( sessionId ).chatId, text, 5000, sessionId ) }
    function onPluginNoticeWithdrawn( sessionId ) { shell.withdrawSessionSnackbar( sessionId ) }
    // Later: a chat's first message is told here before its row is in the list.
    function onWindowShowRequested( messageChatId ) { Qt.callLater( shell.showMessagedChat, messageChatId ) }
    function onChatOpenRequested( messageChatId, messageUuid )
    {
      if( messageChatId === 0 ) // no one chat (a tray balloon among several chats'): the chat list, as the Chats tab tapped again
      {
        shell.showTab( shell.chatsTabIndex )
        shell.pane( shell.chatsTabIndex ).goToRoot()
        return
      }
      const chat = chatListModel.chatAsMap( messageChatId )
      if( Object.keys( chat ).length === 0 )
        return // the chat no longer has a row (e.g. its last message was deleted) -- nothing sensible to open

      shell.openConversation( { chatId: chat.chatId, chatTitle: chat.title,
        chatColorHex: chat.colorHex, chatAvatarVersion: chat.avatarVersion } )
    }
  }

  // Who could not be rung and why, and the microphone refused: a line each.
  Connections
  {
    target: ringController
    function onNoticeRequested( text ) { shell.showSnackbarInFront( text, 5000 ) }
    function onMicrophoneDenied( text ) { shell.sayMicrophoneDenied( text ) }
  }

  // A voice note the microphone was refused for: the same line, the same button, as a ring's.
  Connections
  {
    target: voiceRecorder
    function onMicrophonePermissionDenied() { shell.sayMicrophoneDenied( microphoneAccess.deniedText() ) }
  }

  /** The microphone refused: the line, and the button to the system's page where the person can allow it. */
  function sayMicrophoneDenied( text )
  {
    const action = microphoneAccess.canOpenSettings() ? { text: microphoneAccess.settingsActionText(), run: () => microphoneAccess.openSettings() } : null
    shell.showSnackbarInFront( text, action ? 10000 : 8000, action )
  }

  // "Share..." on a file whose sheet could not open: why, in one line.
  Connections
  {
    target: systemShare
    function onFailed( reason ) { shell.showSnackbarInFront( reason, 5000 ) }
  }

  // The support file is written (Settings > Help, "Ask for help"): a desktop opens its folder, a phone -- with no Downloads
  // folder to open -- its share sheet on the file, as WhatsApp's chat export does; the person attaches it, BeeBEEP sends nothing.
  Connections
  {
    target: supportController
    function onFileMade( path, folder_url, file_name )
    {
      if( Qt.platform.os === "android" || Qt.platform.os === "ios" )
        systemShare.share( path, "application/zip", shell )
      else
        Qt.openUrlExternally( folder_url ) // own: the folder this side wrote the support file in
      //: %1 is the file's name.
      shell.showSnackbar( qsTr( "Saved: %1" ).arg( file_name ), 5000 )
    }
    function onFailed( sentence ) { shell.showSnackbar( sentence, 8000 ) }
  }

  // A crash report's file is written, shown in its folder and named in the mail: this says so where the person is.
  Connections
  {
    target: crashReportController
    //: %1 is the file's name.
    function onFileMade( file_name ) { shell.showSnackbar( qsTr( "Saved: %1" ).arg( file_name ), 5000 ) }
    function onFailed( sentence ) { shell.showSnackbar( sentence, 8000 ) }
  }

  // The screen refused by the system (macOS' Screen Recording): where to allow it, in one line.
  Connections
  {
    target: screenCapturePermission
    function onDenied( text ) { shell.showSnackbarInFront( text, 8000 ) }
  }

  // Reuses the exact same snackbar as appController.notificationReceived()
  // above -- both are transient, never-persisted text, and neither needs its
  // own UI component.
  Connections
  {
    target: fileTransferController
    function onFileTransferWarning( chatId, text ) { shell.showSnackbarFor( chatId, text, 3000 ) }
    function onSameFileQuestionAsked( actionId, chatId, chatName, fileNames )
    {
      const notices = shell.chatNotices( chatId ) || window_notices
      notices.askSameFile( actionId, chatId, chatName, fileNames )
    }
    function onFileTransferError( messageId, chatId, reason ) { shell.showSnackbarFor( chatId, reason, 3000 ) }
  }

  // The snackbar and the questions of this window; a chat's own window has its own (ChatWindow).
  WindowNotices
  {
    id: window_notices
    objectName: "windowNotices"
    anchors.fill: parent
    putAway: shell.putAway
    covered: shell.covered || shell.putAway
    overAView: shell.noticesGoOverAView
    gameNoticeClearance: shell.gameNoticeClearance
    // Above the bottom tabs while they show (their height holds the safe area already), never over them; above a phone's
    // chat's composer where the chat took the tabs' place; above the safe area otherwise.
    edgeClearance: tab_bar.visible ? tab_bar.height : 0
    bottomClearance: tab_bar.visible ? tab_bar.height : shell.chatComposerClearance
    safeBottom: shell_safe_area.SafeArea.margins.bottom
    onScreenRequested: function( screen ) { shell.showScreen( screen, {} ) }
  }

  // Over everything of the Shell while a double click begun on a row may still end (guardDoubleClick()): only a press
  // where that one began is kept, a press anywhere else goes through. The keyboard never meets it.
  MouseArea
  {
    id: double_click_guard
    objectName: "doubleClickGuard"
    property point from
    anchors.fill: parent
    z: 1000
    // Not there at all between two double clicks: nothing over the Shell for what looks at its items.
    visible: double_click_guard_time.running
    onPressed: function( mouse )
    {
      const distance = Qt.styleHints.mouseDoubleClickDistance
      mouse.accepted = Math.abs( mouse.x - from.x ) <= distance && Math.abs( mouse.y - from.y ) <= distance
    }
    onReleased: double_click_guard_time.stop() // one press kept, no more
  }

  Timer
  {
    id: double_click_guard_time
    interval: Qt.styleHints.mouseDoubleClickInterval
  }
}
