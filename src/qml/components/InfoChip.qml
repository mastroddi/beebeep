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

// A centered, wrapping notice chip inside a conversation -- the honey
// "end-to-end encrypted" note at the top of a chat: the one place
// honeySoftColor/textOnHoneyColor carry a message rather than a status. Icon
// optional, a chevron when a tap on it opens something (whoever holds it
// takes the tap). Sized by its text up to maxWidth.
Rectangle
{
  id: info_chip

  property string text
  property string iconName
  property real maxWidth: 300
  /** A tap opens something: a chevron after the text. */
  property bool navigates: false

  implicitWidth: chip_row.implicitWidth + 24
  implicitHeight: chip_row.implicitHeight + 14
  radius: theme.chipRadius
  color: theme.honeySoftColor

  Row
  {
    id: chip_row
    anchors.centerIn: parent
    spacing: 6

    Icon
    {
      visible: info_chip.iconName.length > 0
      name: info_chip.iconName
      size: 14
      color: theme.textOnHoneyColor
      anchors.verticalCenter: parent.verticalCenter
    }

    PlainLabel
    {
      width: Math.min( implicitWidth, info_chip.maxWidth - 24 - ( info_chip.iconName.length > 0 ? 20 : 0 ) - ( info_chip.navigates ? 20 : 0 ) )
      text: info_chip.text
      wrapMode: Text.Wrap
      horizontalAlignment: Text.AlignHCenter
      font.pointSize: theme.fontSizeCaption
      color: theme.textOnHoneyColor
      anchors.verticalCenter: parent.verticalCenter
    }

    Icon
    {
      visible: info_chip.navigates
      name: "chevron-right"
      mirrorInRtl: true
      size: 14
      color: theme.textOnHoneyColor
      anchors.verticalCenter: parent.verticalCenter
    }
  }
}
