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

// Before a private chat's messages join the chat with another contact: the
// person's way to put a history where it belongs (a contact met again under
// a new identity, both kept). A ConfirmDialog: Associate outlined in the
// danger colour, Cancel with the focus, so Enter never moves anything. The
// caller sets who and opens it; Associate asks UserListModel, nothing else.
ConfirmDialog
{
  id: associate_chat_dialog

  /** The chat whose messages move: its contact's id and name. */
  property var fromUserId: 0
  property string fromName
  /** The contact whose chat they join: id and name. */
  property var toUserId: 0
  property string toName

  //: A dialog's title: %1 the contact whose chat this chat's messages would join.
  heading: qsTr( "Associate this chat with %1?" ).arg( associate_chat_dialog.toName )
  actions: ConfirmAction
  {
    //: Confirms: this chat's messages join the chat with that contact.
    text: qsTr( "Associate" )
    onTriggered: userListModel.associateChat( associate_chat_dialog.fromUserId, associate_chat_dialog.toUserId )
  }

  PlainLabel
  {
    width: associate_chat_dialog.availableWidth
    wrapMode: Text.WordWrap
    //: %1 the contact whose chat the messages join, %2 the contact of this chat, who stays.
    text: qsTr( "Its messages join your chat with %1. %2 stays in your contacts, with an empty chat." ).arg( associate_chat_dialog.toName ).arg( associate_chat_dialog.fromName )
  }
}
