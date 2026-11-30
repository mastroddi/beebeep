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

// One bar's own condition, told to SmartTopBars (topBars): the bar says
// whether it is wanted, topBars decides whether it is shown. Placed inside
// the bar it speaks for; gone with it, its wish goes too.
QtObject
{
  id: top_bar_wish

  /** The bar's object name, as SmartTopBars' table knows it. */
  required property string bar
  /** The bar's own condition: it would be on screen if it were alone. */
  property bool wanted: false

  onWantedChanged: topBars.setWanted( bar, wanted )
  Component.onCompleted: topBars.setWanted( bar, wanted )
  Component.onDestruction: topBars.setWanted( bar, false )
}
