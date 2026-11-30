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
import "NetworkColors.js" as NetworkColors

// "Network 2 of 3" and one small hexagon per step, at the top of the
// content: the one asked now in its soft colour, a done one filled with a
// check, both in their own step's colour; the ones to come an outline. The
// words say it too, never the colour alone.
Row
{
  id: step_counter

  /** The words: "Network 2 of 3", "2 of 2". */
  property string text
  /** The step shown now, from 0. */
  property int current: 0
  /** For each step, whether it is done; its length is the number of steps. */
  property var done: []
  /** Every cell in the first colour: the welcome's steps, which are not networks. */
  property bool oneColor: false

  spacing: 8

  Accessible.role: Accessible.StaticText
  Accessible.name: step_counter.text

  PlainLabel
  {
    anchors.verticalCenter: parent.verticalCenter
    text: step_counter.text // fits: a few words, centred over the page's whole width
    Accessible.ignored: true // the counter's name
    font.pointSize: theme.fontSizeCaption
    font.weight: Font.DemiBold
    color: theme.textSecondaryColor
  }

  Repeater
  {
    model: step_counter.done.length

    Item
    {
      id: step_cell
      objectName: "stepCell"

      required property int index
      readonly property bool isDone: !!step_counter.done[ index ]
      readonly property bool isNow: !isDone && index === step_counter.current
      readonly property int colorIndex: step_counter.oneColor ? 0 : index

      anchors.verticalCenter: parent.verticalCenter
      width: 16
      height: 16
      Accessible.ignored: true

      Hexagon
      {
        anchors.fill: parent
        color: step_cell.isDone ? NetworkColors.base( theme, step_cell.colorIndex )
             : step_cell.isNow ? NetworkColors.soft( theme, step_cell.colorIndex ) : "transparent"
        borderColor: step_cell.isDone || step_cell.isNow ? NetworkColors.base( theme, step_cell.colorIndex ) : theme.dividerColor
        borderWidth: 2.4
      }

      Icon
      {
        anchors.centerIn: parent
        visible: step_cell.isDone
        name: "check"
        size: 10
        color: NetworkColors.onBase( theme, step_cell.colorIndex )
      }
    }
  }
}
