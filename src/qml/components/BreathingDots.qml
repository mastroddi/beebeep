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
import QtQuick
import QtQuick.Controls

// Three dots that breathe after a state that lasts ("Voice call in
// progress", "Ringing"): "...", "..", ".", "..", every 450 ms, in a width
// kept for three so nothing beside them moves. Only while visible; hidden
// from a screen reader, which hears the state's own words.
PlainLabel
{
  id: breathing_dots

  property int step: 0
  readonly property var counts: [ 3, 2, 1, 2 ]

  width: dots_metrics.advanceWidth
  text: ".".repeat( counts[ step ] )
  Accessible.ignored: true

  TextMetrics
  {
    id: dots_metrics
    font: breathing_dots.font
    text: "..."
  }

  Timer
  {
    interval: 450
    repeat: true
    running: breathing_dots.visible
    onTriggered: breathing_dots.step = ( breathing_dots.step + 1 ) % breathing_dots.counts.length
  }
}
