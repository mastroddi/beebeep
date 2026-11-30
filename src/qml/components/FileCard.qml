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

// The file attachment card inside a message bubble: a file glyph on an
// accent-soft tile, the file name, and a one-line meta ("214 KB · Sent").
// Purely presentational -- the transfer controls (Accept/Reject, progress,
// Pause/Cancel) stay in MessageBubble.qml below it, since which ones apply
// is that delegate's own state machine.
Rectangle
{
  id: file_card

  property string fileName
  property string meta
  /** Tap target, e.g. open the completed file -- a no-op when unset. */
  signal clicked()
  /** A long press, e.g. the menu of the message the card belongs to -- a no-op when unset. */
  signal pressAndHold()

  implicitWidth: Math.max( 200, file_card_row.implicitWidth + 24 )
  implicitHeight: file_card_row.implicitHeight + 20
  radius: theme.chipRadius
  color: theme.accentSoftColor

  RowLayout
  {
    id: file_card_row
    anchors.fill: parent
    anchors.margins: 10
    spacing: 10

    Icon
    {
      name: "file"
      size: 26
      color: theme.accentColor
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 2

      PlainLabel
      {
        Layout.fillWidth: true
        text: file_card.fileName
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        elide: Text.ElideMiddle
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: text.length > 0
        text: file_card.meta
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        elide: Text.ElideRight
      }
    }
  }

  MouseArea
  {
    anchors.fill: parent
    onClicked: file_card.clicked()
    onPressAndHold: file_card.pressAndHold()
  }
}
