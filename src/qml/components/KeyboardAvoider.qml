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

// How much of the window the on-screen keyboard covers, in logical pixels,
// and the focused field kept in sight above it: the Window's content stops
// that far above the bottom edge, so the header never moves.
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

  /** The focused field, when the keyboard covers it, scrolled into view inside its nearest vertical Flickable that can scroll. A no-op when it is already visible. */
  function keepFocusedFieldVisible()
  {
    const field = targetWindow ? targetWindow.activeFocusItem : null
    if( inset <= 0 || !field )
    {
      trackedFlickable = null
      return
    }

    let outermost = null
    let scrolling = null
    for( let ancestor = field.parent; ancestor; ancestor = ancestor.parent )
    {
      // A tab pager is a Flickable too, across: never the one to move.
      if( !( ancestor instanceof Flickable ) || ancestor.orientation === ListView.Horizontal )
        continue
      outermost = ancestor
      if( !scrolling && ancestor.contentHeight > ancestor.height )
        scrolling = ancestor
    }
    trackedFlickable = outermost

    const margin = 16
    const visible_bottom = targetWindow.height - inset
    if( !scrolling || field.mapToItem( null, 0, field.height ).y + margin <= visible_bottom )
      return

    const field_bottom = field.mapToItem( scrolling.contentItem, 0, field.height ).y
    const max_content_y = scrolling.originY + scrolling.contentHeight + scrolling.bottomMargin - scrolling.height
    scrolling.contentY = Math.min( max_content_y, Math.max( scrolling.contentY, field_bottom + margin - scrolling.height ) )
  }
}
