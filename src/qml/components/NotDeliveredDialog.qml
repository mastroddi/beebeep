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
import "NameListText.js" as NameListText

// What a bubble's "!" opens: who did not get the message, and what can be
// done. **Send again** only outside the room: the room is whoever is
// online now, and a message that reached nobody in time is written again
// there. **Delete** is the bubble's own delete, with its
// own confirmation. A ConfirmDialog: Send again the filled one, Delete in
// the danger colour, Cancel with the focus. The caller centers it and
// handles the signals.
ConfirmDialog
{
  id: not_delivered_dialog

  /** Who it was not delivered to, by name. */
  property var names: []
  /** False in the room: no Send again there. */
  property bool canSendAgain: true

  signal sendAgain()
  signal deleteRequested()

  heading: qsTr( "Not delivered" )
  actions: [
    ConfirmAction
    {
      visible: not_delivered_dialog.canSendAgain
      text: qsTr( "Send again" )
      accessibleName: qsTr( "Send the message again" )
      onTriggered: not_delivered_dialog.sendAgain()
    },
    ConfirmAction
    {
      text: qsTr( "Delete" )
      accessibleName: qsTr( "Delete the message" )
      destructive: true
      onTriggered: not_delivered_dialog.deleteRequested()
    }
  ]

  ColumnLayout
  {
    width: not_delivered_dialog.availableWidth
    spacing: 8

    PlainLabel
    {
      objectName: "notDeliveredText"
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: not_delivered_dialog.canSendAgain
        ? qsTr( "%1 did not receive this message: %2 stopped trying. Send it again, and it waits for them once more." )
            .arg( NameListText.joinAll( not_delivered_dialog.names ) ).arg( Qt.application.name )
        //: %1 the people, %2 the room's name, BEEP.
        : qsTr( "%1 did not receive this message in time. %2 reaches whoever is online now: write it again there." )
            .arg( NameListText.joinAll( not_delivered_dialog.names ) ).arg( appController.defaultChatTitle )
    }
  }
}
