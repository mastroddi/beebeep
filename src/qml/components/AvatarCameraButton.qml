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

// The camera on an avatar's corner: a picture is chosen with it, your own or
// a group's. A button of its own, drawn over the avatar: the keyboard and a
// screen reader reach it as the finger does. Its owner opens the
// AvatarPhotoChooser. **The target is larger than the disc**: the platform's
// touch target around it, anchored to the avatar's corner by overhang.
AbstractButton
{
  id: avatar_camera_button
  objectName: "avatarCameraButton"

  /** The disc's side, its ring included. */
  property int side: 36
  /** The target's margin around the disc. */
  readonly property int margin: Math.max( 0, Math.ceil( ( theme.touchTargetSize - side ) / 2 ) )
  /** How far the button goes past the avatar's right and bottom edges: the disc's 2 px and the margin. */
  readonly property int overhang: margin + 2

  text: qsTr( "Choose photo" )
  implicitWidth: side + 2 * margin
  implicitHeight: side + 2 * margin
  padding: 0
  topInset: margin
  bottomInset: margin
  leftInset: margin
  rightInset: margin
  focusPolicy: Qt.StrongFocus
  hoverEnabled: true
  display: AbstractButton.IconOnly
  Accessible.role: Accessible.Button
  Accessible.name: text
  Accessible.onPressAction: avatar_camera_button.click()
  Keys.onReturnPressed: avatar_camera_button.click()
  Keys.onEnterPressed: avatar_camera_button.click()

  HoverHandler { cursorShape: Qt.PointingHandCursor }

  contentItem: Item
  {
    Icon
    {
      anchors.centerIn: parent
      name: "camera"
      size: Math.round( avatar_camera_button.side / 2 )
      color: theme.textOnAccentColor
    }
  }

  // The page's own colour around it, off the picture; the text's with the keyboard's focus.
  background: Rectangle
  {
    radius: width / 2
    color: avatar_camera_button.down ? theme.accentStrongColor : theme.accentColor
    border.width: 3
    border.color: avatar_camera_button.visualFocus ? theme.textPrimaryColor : theme.backgroundColor
  }

  PlainToolTip
  {
    visible: avatar_camera_button.hovered
    delay: 600
    plainText: avatar_camera_button.text
  }
}
