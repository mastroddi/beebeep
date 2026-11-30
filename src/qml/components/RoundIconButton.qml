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

// A round, frameless icon button -- a voice note's play/pause, in the
// bubble and in the compose preview. **Not a flat Button**: Fusion draws
// a square frame around a flat Button on hover and focus, which read as a
// stray box around a round glyph. Here the only chrome is a soft accent
// disc that fades in on hover and fills on press, and the button never
// takes keyboard focus away from the composer. Set text for the
// accessible name even though only the icon shows.
AbstractButton
{
  id: round_icon_button

  /** File stem under assets/icons/, e.g. "play" for play.svg. */
  property string name
  property color color: theme.accentColor
  property int iconSize: 24

  implicitWidth: 36
  implicitHeight: 36
  focusPolicy: Qt.NoFocus
  hoverEnabled: true
  display: AbstractButton.IconOnly
  Accessible.name: text

  contentItem: Item
  {
    Icon
    {
      anchors.centerIn: parent
      name: round_icon_button.name
      size: round_icon_button.iconSize
      color: round_icon_button.enabled ? round_icon_button.color : theme.textDisabledColor
    }
  }

  background: Rectangle
  {
    radius: width / 2
    color: theme.accentSoftColor
    opacity: !round_icon_button.enabled ? 0 : round_icon_button.pressed ? 1 : round_icon_button.hovered ? 0.7 : 0

    Behavior on opacity { NumberAnimation { duration: 100 } }
  }
}
