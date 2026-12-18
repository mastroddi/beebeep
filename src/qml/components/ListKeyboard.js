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

.pragma library

// The row of a list the keyboard has reached, shown: a ListView moves its
// current row with the arrows and gives it the focus with no reason a
// control counts as the keyboard's, so the row's visualFocus stayed false
// and nothing on the screen said which row Enter would open. **One place
// for every list whose rows take the keyboard's focus**: a ListView moves
// through them by the arrows whether it was asked to or not.

/** To call from the list's Keys.onPressed, before the list itself moves: an arrow's row draws the keyboard's focus. The event is left to the list. */
function showRowReached( list, event )
{
  if( event.key !== Qt.Key_Up && event.key !== Qt.Key_Down )
    return
  Qt.callLater( function()
  {
    if( list && list.currentItem && list.currentItem.activeFocus )
      list.currentItem.focusReason = Qt.TabFocusReason
  } )
}
