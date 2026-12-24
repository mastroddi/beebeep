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

// Whether a page of a phone or a tablet is too low for all it shows, its
// on-screen keyboard open: what somebody types in then stays in sight, and
// the rest gives way, as in WhatsApp and Telegram. The page says how much
// each stage needs and hides by `stage`.
//
// **From heights alone, and once they are still**: the keyboard slides in
// over several frames, and a line more in the field is not a reason to move
// the page, so the page counts the field at one line. A computer never
// changes: its window is as low as the person made it.
QtObject
{
  id: low_room

  /** The page's height, and what it needs whole. */
  property real height: 0
  property real needed: 0
  /** What it needs with its first concession made; the same as needed where there is only one stage. */
  property real neededShorter: needed
  property bool enabled: formFactor.isTouch

  /** What the heights ask for now. */
  readonly property int wanted: !enabled || height <= 0 || height >= needed ? 0 : height >= neededShorter && neededShorter < needed ? 1 : 2
  /** 0: all of it. 1: the first concession. 2: the header goes too. */
  property int stage: 0

  onWantedChanged: settled.restart()
  onHeightChanged: if( wanted !== stage ) settled.restart()

  property Timer settled: Timer
  {
    interval: 80
    onTriggered: low_room.stage = low_room.wanted
  }
}
