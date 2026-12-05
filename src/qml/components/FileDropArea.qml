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

// Files dragged from the desktop onto a chat -- the open conversation, or a
// chat's row in ChatsScreen.qml / a contact's in ContactsScreen.qml.
// Desktop only. While a drag hovers, the overlay says where the files will
// go, or why they will not; the decision is
// FileTransferController::dropRefusal()'s, the same places the attach
// button leads nowhere. **A drop sends nothing by itself**: filesDropped()
// hands the files, in the order dropped, to the chat's strip, where they
// wait for Send (the open chat's own, or the chat a row opens); a refused
// drop is ignored. The drag is accepted even when refused, so the overlay
// can say why.
DropArea
{
  id: file_drop_area

  /** The chat the files go to: a user id for a private chat, a group id, or ID_DEFAULT_CHAT. */
  property var chatId
  /** How the overlay names that chat. */
  property string chatTitle
  /** A row's overlay: one short line over the row instead of the centred card. */
  property bool compact: false

  property string refusal: ""
  /** The administrator's words for a drop of file types this computer refuses ("fileType"). */
  property string fileTypeWords: ""
  readonly property bool hovering: containsDrag

  /** Files dropped where they may go: the chat's strip takes them. */
  signal filesDropped( var urls )

  enabled: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
  keys: [ "text/uri-list" ]

  function refusalText( code )
  {
    switch( code )
    {
    //: %1 is the room's name, BEEP.
    case "defaultChat": return qsTr( "Files can't be sent to %1" ).arg( appController.defaultChatTitle )
    case "noRecipients": return qsTr( "Nobody here to send files to" )
    case "folder": return qsTr( "Folders can't be sent: drop files" )
    case "fileType": return file_drop_area.fileTypeWords
    default: return qsTr( "Only files on this computer can be sent" )
    }
  }

  onEntered: function( drag )
  {
    file_drop_area.refusal = fileTransferController.dropRefusal( file_drop_area.chatId, drag.urls )
    file_drop_area.fileTypeWords = file_drop_area.refusal === "fileType" ? fileTransferController.fileTypeRefusal( drag.urls ) : ""
    drag.accepted = true
  }
  onDropped: function( drop )
  {
    if( fileTransferController.dropRefusal( file_drop_area.chatId, drop.urls ).length > 0 )
    {
      drop.accepted = false
      return
    }
    drop.acceptProposedAction()
    file_drop_area.filesDropped( drop.urls )
  }

  Rectangle
  {
    anchors.fill: parent
    anchors.margins: file_drop_area.compact ? 0 : 8
    visible: file_drop_area.hovering
    z: 100
    radius: file_drop_area.compact ? 0 : theme.cardRadius
    color: Qt.rgba( theme.surfaceColor.r, theme.surfaceColor.g, theme.surfaceColor.b, 0.92 )
    border.width: 2
    border.color: file_drop_area.refusal.length > 0 ? theme.textSecondaryColor : theme.accentColor

    PlainLabel
    {
      anchors.centerIn: parent
      width: parent.width - 24
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.Wrap
      maximumLineCount: file_drop_area.compact ? 2 : 4
      elide: Text.ElideRight
      text: file_drop_area.refusal.length > 0 ? file_drop_area.refusalText( file_drop_area.refusal )
                                              : qsTr( "Drop to send to %1" ).arg( file_drop_area.chatTitle )
      color: file_drop_area.refusal.length > 0 ? theme.textSecondaryColor : theme.accentColor
      font.bold: true
      font.pixelSize: file_drop_area.compact ? 13 : 16
    }
  }
}
