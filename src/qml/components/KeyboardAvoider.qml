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

// The focused control kept in sight on every page that scrolls, and how much
// of the window the on-screen keyboard covers, in logical pixels: the
// Window's content stops that far above the bottom edge, so the header never
// moves.
//
// **Deliberately our own adjustResize**: an edge-to-edge Android window is
// never resized for the keyboard, and left alone Qt pans the whole window up
// -- on Android and on iOS alike -- pushing the header off the top.
// keyboardRectangle is in physical pixels on Android. iOS reads UIKit's own
// frame instead (IosKeyboardFrame): Qt's rectangle there is empty while the
// keyboard moves and carries the pan afterwards. A keyboard that does not
// reach the window's bottom edge (iPad's floating or split one) covers no
// strip of the window.
QtObject
{
  id: keyboard_avoider

  /** The Window the keyboard covers. */
  property var targetWindow: null
  // The four inputs are properties so that a test can state them.
  property string platform: Qt.platform.os
  property bool keyboardVisible: Qt.inputMethod.visible
  property rect keyboardRectangle: Qt.inputMethod.keyboardRectangle
  property real pixelRatio: 1
  /** UIKit's frame of the keyboard, in the window's points: iOS only. */
  property rect iosFrame: typeof iosKeyboardFrame === "undefined" ? Qt.rect( 0, 0, 0, 0 ) : iosKeyboardFrame.rectangle

  readonly property real inset:
  {
    if( !targetWindow || !keyboardVisible )
      return 0
    if( platform === "android" )
      return keyboardRectangle.height > 0 ? Math.max( 0, targetWindow.height - keyboardRectangle.y / pixelRatio ) : 0
    if( platform !== "ios" || iosFrame.height <= 0 )
      return 0
    // Docked means reaching the window's bottom edge; on its way down it is below that edge and covers nothing.
    if( iosFrame.y + iosFrame.height < targetWindow.height - 1 )
      return 0
    return Math.max( 0, targetWindow.height - iosFrame.y )
  }

  /** The focused field's outermost vertical Flickable, the page's own: its next measures are heard. */
  property var trackedFlickable: null

  /**
   * **Deliberately no fixed wait**: the inset moves before the layouts have their next pass, when the page still
   * measures its old height and would not scroll. Each new measure asks again, so the scroll follows the layout
   * however long it takes, and asks nothing once the field is in sight.
   */
  property Connections pageMeasures: Connections
  {
    target: keyboard_avoider.trackedFlickable
    enabled: keyboard_avoider.inset > 0
    function onHeightChanged() { Qt.callLater( keyboard_avoider.keepFocusedFieldVisible ) }
    function onContentHeightChanged() { Qt.callLater( keyboard_avoider.keepFocusedFieldVisible ) }
  }

  /** The room kept above and below what is brought into sight, its focus ring's included. */
  readonly property int focusMargin: 16

  // Asked after the focus has moved and the page has had its pass.
  property Connections focusChanges: Connections
  {
    target: keyboard_avoider.targetWindow
    function onActiveFocusItemChanged() { Qt.callLater( keyboard_avoider.keepFocusedFieldVisible ) }
  }
  onInsetChanged: Qt.callLater( keyboard_avoider.keepFocusedFieldVisible )

  /**
   * The focused control, when it is not wholly in sight, scrolled just into it inside every vertical Flickable around
   * it that can scroll: Tab reaches what is below a page's edge and shows it, and a field the keyboard covers comes
   * above it. A no-op when it is already in sight. **Deliberately ours**: Qt scrolls nothing to the focus inside a
   * Flickable, and a focus out of sight is no visible focus.
   *
   * **With no on-screen keyboard, only for a move of the keyboard's own**: a press on a control half under the edge
   * would move it from under the pointer before the release, and a focus that comes back with the window, or from a
   * popup closed, would take the page from where the person has scrolled it.
   */
  function keepFocusedFieldVisible()
  {
    const field = targetWindow ? targetWindow.activeFocusItem : null
    let outermost = null
    if( field && ( inset > 0 || isKeyboardsMove( field.focusReason ) ) )
    {
      for( let ancestor = field.parent; ancestor; ancestor = ancestor.parent )
      {
        // A tab pager is a Flickable too, across: never the one to move.
        if( !( ancestor instanceof Flickable ) || ancestor.orientation === ListView.Horizontal )
          continue
        outermost = ancestor
        if( ancestor.contentHeight > ancestor.height )
          showInside( ancestor, field )
      }
    }
    trackedFlickable = inset > 0 ? outermost : null
  }

  function isKeyboardsMove( reason )
  {
    return reason === Qt.TabFocusReason || reason === Qt.BacktabFocusReason || reason === Qt.ShortcutFocusReason
  }

  function holds( ancestor, item )
  {
    for( let parent_item = item; parent_item; parent_item = parent_item.parent )
    {
      if( parent_item === ancestor )
        return true
    }
    return false
  }

  function showInside( page, field )
  {
    let top = field.mapToItem( page.contentItem, 0, 0 ).y
    let bottom = top + field.height
    // A list moves to its current row by itself, with no margin: a few pixels more would fight with it.
    const margin = page.positionViewAtIndex ? 0 : focusMargin
    if( bottom - top + 2 * margin > page.height )
    {
      // Taller than the page: a text's cursor line, or the control's top unless it fills the page already.
      const cursor = field.cursorRectangle
      if( cursor )
      {
        top = field.mapToItem( page.contentItem, 0, cursor.y ).y
        bottom = top + cursor.height
      }
      else if( top <= page.contentY && bottom >= page.contentY + page.height )
        return
      else
        bottom = top
    }
    const first = page.originY - page.topMargin
    // A field in a list's header, over the rows: the header from its top, where there is room for both. The keyboard on
    // its way leaves the list lower than the field for a moment, and what scrolled then would stay, the header cut.
    if( page.headerItem && holds( page.headerItem, field ) && bottom - first <= page.height )
      top = first
    const last = Math.max( first, page.originY + page.contentHeight + page.bottomMargin - page.height )
    if( top - margin < page.contentY )
      page.contentY = Math.max( first, top - margin )
    else if( bottom + margin > page.contentY + page.height )
      page.contentY = Math.min( last, bottom + margin - page.height )
  }
}
