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

// The question before a live game ends: leaving a live table ends the game
// for everyone (a session has no way yet to lose one person and go on), and
// a game for one that is not kept (`alone`: cards against the computer) is
// lost. Asked closing its window, and by End for one alone. A ConfirmDialog: Leave in the danger colour, "Stay" in place of
// Cancel, with the focus. The caller centers it and handles `left`.
ConfirmDialog
{
  id: leave_game_dialog

  /** The game's name, as the window's title shows it. */
  property string gameName: ""
  /** A game for one: nobody else to end it for, the game itself is what goes. */
  property bool alone: false

  signal left()

  //: The button that keeps playing: the window stays.
  cancelText: qsTr( "Stay" )
  cancelAccessibleName: qsTr( "Stay in the game" )
  actions: ConfirmAction
  {
    //: The button that leaves a live game, ending it for everyone.
    text: qsTr( "Leave" )
    //: What a screen reader says for the Leave button: %1 is the game.
    accessibleName: leave_game_dialog.alone ? text : qsTr( "Leave %1, ending it for everyone" ).arg( leave_game_dialog.gameName )
    destructive: true
    onTriggered: leave_game_dialog.left()
  }

  //: The title of the question closing a live game's window: %1 is the game ("Card games").
  heading: qsTr( "Leave %1?" ).arg( leave_game_dialog.gameName )

  ColumnLayout
  {
    width: leave_game_dialog.availableWidth
    spacing: 8

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: leave_game_dialog.alone ? qsTr( "The game in progress will be lost." ) : qsTr( "The game ends for everyone." )
    }
  }
}
