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

// "Remove photo", under your own avatar while it is a picture: the initials
// again, for everybody. **No question first**, as on WhatsApp and Telegram
// nothing is lost that choosing again does not give back. Only for your own:
// a group's avatar has none.
ActionButton
{
  id: remove_photo_button
  objectName: "removePhotoButton"

  /** Where the focus goes: this button leaves with the picture. */
  required property Item cameraButton

  kind: "danger"
  text: qsTr( "Remove photo" )
  visible: appController.localAvatarSet
  onClicked:
  {
    if( remove_photo_button.activeFocus )
      remove_photo_button.cameraButton.forceActiveFocus( remove_photo_button.visualFocus ? Qt.TabFocusReason : Qt.OtherFocusReason )
    appController.removeAvatar()
  }
}
