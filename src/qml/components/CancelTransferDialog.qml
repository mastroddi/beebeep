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

// Cancelling a file transfer asks first: a cancelled transfer cannot be
// resumed, the file has to be sent again -- one tap on the wrong one of
// Pause and Cancel, side by side under a progress bar, was all it took.
// "Cancel transfer" is outlined in the danger colour and "Continue" has the
// focus: "Cancel" beside "Cancel transfer" would read as the same verb twice,
// and "Continue" fits a file sent and a file received. Shared by a chat's
// bubble and the transfers' page: the caller centers it, names the file and
// handles onCancelConfirmed.
ConfirmDialog
{
  id: cancel_transfer_dialog

  /** The file's name, as the bubble or the row shows it. */
  property string fileName: ""

  /** The person chose to cancel: the dialog has closed. */
  signal cancelConfirmed()

  objectName: "cancelTransferDialog"
  heading: qsTr( "Cancel transfer" )
  //: The button that keeps a file transfer going, beside "Cancel transfer".
  cancelText: qsTr( "Continue" )
  cancelAccessibleName: qsTr( "Continue the transfer" )
  actions: ConfirmAction
  {
    text: qsTr( "Cancel transfer" )
    accessibleName: qsTr( "Cancel the transfer of %1" ).arg( cancel_transfer_dialog.fileName )
    destructive: true
    onTriggered: cancel_transfer_dialog.cancelConfirmed()
  }

  PlainLabel
  {
    width: cancel_transfer_dialog.availableWidth
    wrapMode: Text.WordWrap
    //: Asked before a file transfer is cancelled: %1 is the file's name.
    text: qsTr( "Cancel the transfer of %1? It cannot be resumed: the file has to be sent again." ).arg( cancel_transfer_dialog.fileName )
  }
}
