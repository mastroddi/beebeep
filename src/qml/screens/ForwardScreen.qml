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

// Where to forward -- pushed by ConversationScreen.qml's own
// message_list_view.forwardMessages() (from MessageBubble.qml's context
// menu, one message, or the multi-select bottom bar, several) with
// messagesToForward already built. The chats and the people with no chat
// yet, through RecipientPicker.qml: rows are ticked and the button sends, as
// WhatsApp and Telegram. **Never into the room of whoever is online now**
// (the list leaves it out, Core refuses it too): a BEEP is one short line
// written for the moment.
Item
{
  id: forward_screen

  property var messagesToForward: []

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Forward to..." )
      subtitle: qsTr( "%n message(s)", "", forward_screen.messagesToForward.length )
      onBackRequested: forward_screen.StackView.view.back()
    }

    RecipientPicker
    {
      id: forward_picker
      objectName: "forwardPicker"
      multiSelect: true
      Layout.fillWidth: true
      Layout.maximumWidth: forward_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
    }

    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: forward_screen.StackView.view?.readableWidth ?? width

      ActionButton
      {
        objectName: "forwardSendButton"
        wide: true
        kind: "filled"
        iconName: "send"
        Layout.fillWidth: true
        text: qsTr( "Send" )
        Accessible.name: qsTr( "Forward to %n recipient(s)", "", forward_picker.selectedChatIds.length )
        enabled: forward_picker.selectedChatIds.length > 0
        onClicked:
        {
          for( const chat_id of forward_picker.selectedChatIds )
            fileTransferController.forwardMessages( chat_id, forward_screen.messagesToForward )
          forward_screen.StackView.view.back()
        }
      }
    }
  }
}
