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

// The warning before a contact's new identity is linked to the contact
// already known: whoever this is will receive what is written to that
// person from now on, and take their place in the groups managed here. A
// ConfirmDialog: Link outlined in the danger colour, Cancel with the
// focus, so Enter never links. The caller sets who and opens it; Link
// asks UserListModel, nothing else.
ConfirmDialog
{
  id: link_contact_dialog

  /** The identity met now, its chat the one kept. */
  property var newUserId: 0
  /** The contact already known, which becomes its alias. */
  property var oldUserId: 0
  /** The contact's name, as both identities bear it. */
  property string contactName

  //: A dialog's title: %1 the contact already known that the person met now would become.
  heading: qsTr( "Link to %1?" ).arg( link_contact_dialog.contactName )
  actions: ConfirmAction
  {
    //: Confirms: the person met now is that contact; their chats become one.
    text: qsTr( "Link" )
    destructive: true
    onTriggered: userListModel.linkContact( link_contact_dialog.newUserId, link_contact_dialog.oldUserId )
  }

  PlainLabel
  {
    width: link_contact_dialog.availableWidth
    wrapMode: Text.WordWrap
    text: qsTr( "Link only if you are sure this is %1: from now on, whoever this is receives what you write to %1 and takes their place in the groups you manage. Check it in person first if you can." ).arg( link_contact_dialog.contactName )
  }
}
