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

// The choice "Delete" opens when a message may also be deleted for
// everyone: for everyone, for me only, or nothing. A ConfirmDialog: both
// verbs lose a message, so both are in the danger colour and Cancel has
// the focus; the stronger word first. The caller centers it and handles
// the two signals.
ConfirmDialog
{
  id: delete_message_dialog

  /** How many messages the choice is about: one from a bubble, several from the selection. */
  property int count: 1

  signal deleteForEveryone()
  signal deleteForMe()

  actions: [
    ConfirmAction
    {
      text: qsTr( "Delete for everyone" )
      accessibleName: delete_message_dialog.count > 1 ? qsTr( "Delete %n message(s) for everyone", "", delete_message_dialog.count ) : qsTr( "Delete the message for everyone" )
      destructive: true
      onTriggered: delete_message_dialog.deleteForEveryone()
    },
    ConfirmAction
    {
      text: qsTr( "Delete for me" )
      accessibleName: delete_message_dialog.count > 1 ? qsTr( "Delete %n message(s) for me only", "", delete_message_dialog.count ) : qsTr( "Delete the message for me only" )
      destructive: true
      onTriggered: delete_message_dialog.deleteForMe()
    }
  ]

  heading: delete_message_dialog.count > 1 ? qsTr( "Delete %n message(s)", "", delete_message_dialog.count ) : qsTr( "Delete message" )

  ColumnLayout
  {
    width: delete_message_dialog.availableWidth
    spacing: 8

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      //: The question of the delete choice: everyone's copies become "This message was deleted", or only this one goes.
      text: qsTr( "For everyone, every copy shows \"This message was deleted\" in its place. For you, only your copy goes." )
    }
  }
}
