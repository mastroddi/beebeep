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
import QtQuick.Window

// A chat in a window of its own, on a computer (ChatWindows makes it, places
// it and lets it go): the same conversation as the main window's column, in
// a stack of its own for what it opens. Its names for the models that hold
// one chat are its own, from the context it is made in; the rest is the
// application's.
//
// **Escape never closes it**: it already closes the search, a reply and a
// menu, and one press too many would take the window away. Its close button
// does, and Ctrl+W (on a Mac, Cmd+W is the menu bar's own): the draft stays,
// and nothing opens in the main window.
ThemedWindow
{
  id: chat_window
  objectName: "chatWindow"

  /** The conversation's properties, as Shell.openConversation() takes them; `composer` with them when the chat comes from the main window. */
  property var conversationProperties: ({})
  /** The chat's screen, under whatever it opened. */
  property Item conversation: null
  /** What holds its pages: they go before the window. */
  readonly property Item pages: chat_stack
  /** Its snackbar and its questions (Shell.chatNotices()). */
  readonly property Item notices: chat_notices

  width: 480
  height: 640
  minimumWidth: 360
  minimumHeight: 320
  visible: false // placed first, then shown (ChatWindows): it appears once, where it belongs
  color: theme.backgroundColor
  // A name and the application's, as the main window's title: nothing to translate.
  title: ( chat_window.conversation ? chat_window.conversation.chatTitle + " - " : "" ) + Qt.application.name

  LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
  LayoutMirroring.childrenInherit: true

  // Its picture in the taskbar, grey while the person cannot be written to, with a dot for what waits unread; none on the window in use, where a message is read as it comes.
  readonly property bool unreadAway: !( chat_window.active && notificationController.applicationInFront ) && chatMessageListModel.unreadCount > 0
  readonly property string iconKey: chat_window.conversation
    ? [ chat_window.conversation.chatAvatarVersion, chat_window.conversation.chatColorHex, chat_window.unreadAway, chat_window.conversation.headerGrey, chat_window.conversation.chatTitle ].join( "/" ) : ""
  onIconKeyChanged:
  {
    if( chat_window.conversation )
      chatWindows.dress( chat_window, chat_window.conversation.chatId, chat_window.conversation.chatTitle, chat_window.conversation.chatColorHex,
                         chat_window.conversation.headerGrey, chat_window.unreadAway )
  }

  Connections
  {
    target: windowGeometryController
    function onWindowsReset() { windowGeometryController.resetWindow( chat_window, Qt.size( 480, 640 ) ) }
  }

  onClosing: chatWindows.close( chat_window.conversationProperties.chatId )

  Shortcut
  {
    sequences: [ StandardKey.Close ]
    enabled: Qt.platform.os !== "osx" && Qt.platform.os !== "macos"
    onActivated: chat_window.close()
  }

  // BeeBEEP's own keys here too, where no menu bar holds them: Search and the preset messages act on this chat (Shell.ownPage()).
  AppShortcuts
  {
    isMobile: false
    menuBarShown: ( Qt.platform.os === "osx" || Qt.platform.os === "macos" ) && !consoleGuiController.menuBarHidden
  }

  ScreenStack
  {
    id: chat_stack
    objectName: "chatWindowStack"
    anchors.fill: parent
    shown: true
    ownWindow: true
    readableWidth: 720
    onConversationRequested: function( props ) { chatWindows.conversationRequested( props ) }
    onSettingsSectionRequested: function( source, name ) { chatWindows.settingsSectionRequested( source, name ) }
    onDetailRequested: function( source, props ) { chat_stack.push( source, props ) }
    onPlaceChangeRequested: function( conversation )
    {
      const props = conversation.handOver()
      chatWindows.attach( props.chatId, props )
    }
  }

  WindowNotices
  {
    id: chat_notices
    readonly property Item page: chat_stack.currentItem
    anchors.fill: parent
    putAway: chat_window.visibility === Window.Hidden || chat_window.visibility === Window.Minimized
    covered: chat_notices.putAway
    gameNoticeClearance: chat_notices.page && chat_notices.page.gameNoticeClearance !== undefined ? chat_notices.page.gameNoticeClearance : 0
    bottomClearance: chat_notices.page && chat_notices.page.composerClearance !== undefined ? chat_notices.page.composerClearance : 0
  }

  Component.onCompleted:
    chat_window.conversation = chat_stack.push( Qt.resolvedUrl( "../screens/ConversationScreen.qml" ), chat_window.conversationProperties, StackView.Immediate )
}
