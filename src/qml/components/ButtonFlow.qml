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

// A row of buttons laid out from the right, the primary one first in the
// default slot (on the right), wrapping on a narrow window -- with Tab and
// Shift+Tab in the order the row reads, left to right.
//
// **Deliberately the keys, not the order of the children**: a Flow takes
// focus and places its children in one order, so right-to-left placing
// would give Tab the rightmost button first. Only the focused item may take
// Tab before the default chain moves on (QQuickItem: an item that takes
// focus on Tab moves it itself, its parents never see the key), so an
// ActionButton in this row hands Tab and Shift+Tab to moveFocus(): to the
// visible button beside, and past the row's edge on from where the default
// chain leaves the row.
//
// **No button is wider than the row**: see holdButtons().
Flow
{
  id: button_flow
  layoutDirection: Qt.RightToLeft

  property bool movingFocus: false /**< True while moveFocus() moves it: a button so focused is not entering the row. */

  property bool isComplete: false /**< Its buttons are made, and what their width is made of is there. */

  Component.onCompleted:
  {
    isComplete = true
    holdButtons()
  }
  onChildrenChanged: if( isComplete ) Qt.callLater( holdButtons )

  /**
   * @brief No button is wider than the row, and one that would be folds its word: a Flow gives each the width it asks
   * for, even past the window's edge.
   *
   * **Deliberately only that one**: a folding word is centred by itself, a fraction of a pixel away from where it
   * stands otherwise, and a word that fits is drawn as it always was. One whose word is cut in its middle, a person's
   * name in it, holds itself to the row where it is written: a name has no length to fold for.
   * **Never while a button is being created**: its width is asked here, and in a Repeater's row the theme that width
   * is made of is not there yet.
   */
  function holdButtons()
  {
    for( const button of children )
    {
      if( button.folds === undefined || button.textElide === Text.ElideMiddle )
        continue // no ActionButton, or one that holds itself
      const is_too_wide = () => button_flow.width > 0 && button.implicitWidth > button_flow.width
      button.folds = Qt.binding( is_too_wide )
      button.width = Qt.binding( () => is_too_wide() ? button_flow.width : button.implicitWidth )
    }
  }

  /**
   * @brief The row's focusable buttons as it reads: line by line from the top, each line from the left -- from the
   * right where the layout is mirrored for a right-to-left language. By position, never by the children's order: on
   * a wrapped row the first children fill the top line.
   */
  function readingOrder()
  {
    const reading = []
    for( const child of children )
    {
      if( child.visible && child.enabled && child.activeFocusOnTab )
        reading.push( child )
    }
    const from_the_right = effectiveLayoutDirection === Qt.LeftToRight // mirrored: placed from the left, read from the right
    reading.sort( ( a, b ) => a.y !== b.y ? a.y - b.y : ( from_the_right ? b.x - a.x : a.x - b.x ) )
    return reading
  }

  /**
   * @brief A button of the row took the focus: entered by Tab from before the row, the first as it reads takes it; by
   * Shift+Tab from after, the last -- the default chain would give each the other end.
   */
  function focusEntered( button, reason )
  {
    if( movingFocus || ( reason !== Qt.TabFocusReason && reason !== Qt.BacktabFocusReason ) )
      return
    const reading = readingOrder()
    const target = reason === Qt.TabFocusReason ? reading[ 0 ] : reading[ reading.length - 1 ]
    if( target && target !== button )
    {
      movingFocus = true
      target.forceActiveFocus( reason )
      movingFocus = false
    }
  }

  /** @brief Moves the active focus to the next (or previous) button as the row reads; false where no button of the row holds it. */
  function moveFocus( forward )
  {
    const reading = readingOrder()
    const at = reading.findIndex( child => child.activeFocus )
    if( at < 0 )
      return false
    const reason = forward ? Qt.TabFocusReason : Qt.BacktabFocusReason
    const next = at + ( forward ? 1 : -1 )
    if( next >= 0 && next < reading.length )
    {
      movingFocus = true
      reading[ next ].forceActiveFocus( reason )
      movingFocus = false
      return true
    }
    // Out of the row where the default chain leaves it: after its last
    // child going forward, before its first going back.
    const in_tree = Array.from( children ).filter( child => reading.includes( child ) )
    const edge = forward ? in_tree[ in_tree.length - 1 ] : in_tree[ 0 ]
    const beyond = edge.nextItemInFocusChain( forward )
    if( !beyond || beyond === edge )
      return false
    beyond.forceActiveFocus( reason )
    return true
  }
}
