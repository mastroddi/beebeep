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

// The context menu of a chat's row, in the chat list and under "Archive"
// alike: archive or unarchive the chat, mute or unmute it, open it in a window
// of its own where a chat may have one (ChatWindows). Built for the
// row it opens on, so its entries say what a choice would do now. The chat
// with everyone is never archived, and a hidden peer's chat, archived by
// the rule until the peer comes back, has nothing to unarchive: those rows
// get the mute only.
ContextMenu
{
  id: chat_row_menu
  objectName: "chatRowMenu"

  /** The chat the menu was last opened on. */
  property var chatId: 0

  /** "Open in its own window" was chosen. */
  signal ownWindowRequested( var chatId )

  /** Opens the menu for chat_id at x, y inside item -- the row's own contextMenuRequested(). */
  function openFor( item, x, y, chat_id, is_default_chat )
  {
    chat_row_menu.chatId = chat_id
    const archived = appController.isChatArchived( chat_id )
    const muted = appController.isChatMuted( chat_id )
    const menu_entries = []
    if( chatWindows !== null && chatWindows.enabled && !chatWindows.openChats.includes( chat_id ) )
      menu_entries.push( { action: "ownWindow", text: qsTr( "Open in its own window" ), icon: "window-detach" } )
    if( !is_default_chat && !archived )
      menu_entries.push( { action: "archive", text: qsTr( "Archive chat" ), icon: "archive" } )
    else if( !is_default_chat && appController.isChatArchivedByHand( chat_id ) )
      menu_entries.push( { action: "unarchive", text: qsTr( "Unarchive chat" ), icon: "unarchive" } )
    menu_entries.push( muted ? { action: "unmute", text: qsTr( "Unmute notifications" ), icon: "bell" }
                             : { action: "mute", text: qsTr( "Mute notifications" ), icon: "bell-off" } )
    chat_row_menu.entries = menu_entries
    chat_row_menu.popupAt( item, x, y )
  }

  onTriggered: function( action )
  {
    if( action === "archive" || action === "unarchive" )
      appController.setChatArchived( chat_row_menu.chatId, action === "archive" )
    else if( action === "mute" || action === "unmute" )
      appController.setChatMuted( chat_row_menu.chatId, action === "mute" )
    else if( action === "ownWindow" )
      chat_row_menu.ownWindowRequested( chat_row_menu.chatId )
  }
}
