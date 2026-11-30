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

// "Delete conversation" asks first: every message of the chat goes from
// this device, the others keep theirs. A ConfirmDialog: Delete in the
// danger colour, Cancel with the focus, so Enter never deletes. The caller
// centers it and handles deleteConfirmed().
ConfirmDialog
{
  id: delete_conversation_dialog

  signal deleteConfirmed()

  heading: qsTr( "Delete conversation" )
  actions: ConfirmAction
  {
    text: qsTr( "Delete" )
    accessibleName: qsTr( "Delete the conversation" )
    destructive: true
    onTriggered: delete_conversation_dialog.deleteConfirmed()
  }

  ColumnLayout
  {
    width: delete_conversation_dialog.availableWidth
    spacing: 8

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      font.weight: Font.DemiBold
      text: qsTr( "Are you sure you want to delete this chat?" )
    }

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      text: qsTr( "Every message is deleted from this device; the others keep theirs. Files you saved stay where they are." )
    }
  }
}
