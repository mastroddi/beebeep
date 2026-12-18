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
import QtQuick.Layouts

// The page's way on, pinned under its scrolling content: a button
// scrolled below the window's edge, with nothing showing there is more,
// reads as a page with no way on. Placed
// after the page's Flickable, so Tab reaches it after the content, as it
// is seen. It holds the page's one filled button and, at most, one more
// beside it -- outlined, or "danger" for a destructive one -- declared
// first, so the filled one stands on the right, or at the bottom when a
// phone is too narrow for both side by side. Each button is the caller's
// own ActionButton (its objectName, its bindings), with
// Layout.fillWidth: true.
//
// **The one place a pinned bar keeps clear of the phone's edges**: it
// reads the safe area itself, on inset_reader, a line of no height along
// its own bottom edge and never under the page's -- those edges stay where
// the page puts them whatever height the inset gives the bar, so the read
// never feeds back into itself (Qt warns of the loop for an item read from
// its own SafeArea).
// The bottom inset (the home indicator, the gesture or navigation bar) is
// padding under the buttons; a side inset (a phone on its side, the notch)
// widens the side margin past c_sideMargin. Above the shell's tab bar, or
// over the soft keyboard, every inset reads 0 by itself.
//
// **The rounded corners have no API in Qt**, so they are kept clear by
// geometry: a corner arc of radius r cuts into a full-width button whose
// bottom edge is d above the screen's edge by r - sqrt( r^2 - ( r - d )^2 )
// (cornerIntrusion()); with d at least c_cornerClearance that is within
// c_sideMargin for any radius up to c_largestCornerRadius (the iPhone 17's
// ~55, Android's ~40-50 logical px). A phone's insets already keep d well
// above it (34 + 10 on an iPhone, 24 + 10 with gestures, 48 + 10 with
// buttons); the floor acts only on Android, which may report none, while
// the bar still reaches the window's bottom (roundsItsCorners()). Never on
// iOS, a desktop window, nor over the soft keyboard: there the bar does
// not reach the screen's edge.
//
// **The same pair inside a sheet or a dialog** (keepsClearOfEdges false):
// the buttons' form alone -- the filled one last, side by side or stacked
// by width -- with no margin and no inset of its own, which the sheet
// already keeps; a page's buttons and a sheet's then look alike.
Item
{
  id: pinned_action_bar

  /** The buttons, the filled one last. */
  default property alias buttons: button_grid.data
  /** One sentence under the buttons, about what they are about to do; empty for none. */
  property string note: ""
  /** The widest the buttons' row may be, centred: a page's readable width on a wide window. */
  property real readableWidth: width
  /** True while the buttons stand side by side; false stacked, on a phone too narrow for both. */
  readonly property bool sideBySide: button_grid.columns > 1
  /** False inside a sheet or a dialog: no side margin, no padding, no inset -- the container keeps them. */
  property bool keepsClearOfEdges: true
  /** The screen has rounded corners the insets may not cover (roundsItsCorners()). A test sets it. */
  property bool roundedScreen: roundsItsCorners( Qt.platform.os )

  /**
   * Whether a platform's screen may round its corners with no inset to keep clear of them: Android only.
   * **Deliberately not iOS**: iOS reports an inset wherever its corners are round (the home indicator, 34 upright, about 21 on
   * its side), and that plus the padding already clears them; an iPad with a Home button has square corners and no inset, where a
   * floor only added a gap. Android may round its corners and report no inset.
   */
  function roundsItsCorners( os )
  {
    return os === "android"
  }

  /** The least side margin of the buttons, inset or not. */
  readonly property real c_sideMargin: 16
  /** The least distance from the buttons' bottom edge to a rounded screen's edge. */
  readonly property real c_cornerClearance: 20
  /** The largest corner radius kept clear, logical px. */
  readonly property real c_largestCornerRadius: 60
  /** Under the buttons, above any inset. */
  readonly property real c_bottomPadding: 10

  /** The system's insets where the bar stands: what inset_reader reads. */
  readonly property real bottomInset: keepsClearOfEdges ? inset_reader.SafeArea.margins.bottom : 0

  // The page this bar stands on keeps clear of the window's bottom edge through the bar: it says so to its stack
  // (ScreenStack.bottomEdgeOwners), which then leaves the page the whole height down to the edge, the bar's corners and inset its own.
  property Item ownerPage: null
  property Item ownerStack: null
  Component.onCompleted:
  {
    if( !pinned_action_bar.keepsClearOfEdges )
      return
    // The page is the ancestor right under the stack, or under its content item: an attached StackView is not readable from here.
    for( let item = pinned_action_bar; item && item.parent; item = item.parent )
    {
      const above = item.parent
      const stack = above.bottomEdgeOwners !== undefined ? above
                  : above.parent && above.parent.bottomEdgeOwners !== undefined && above === above.parent.contentItem ? above.parent : null
      if( stack )
      {
        pinned_action_bar.ownerPage = item
        pinned_action_bar.ownerStack = stack
        stack.bottomEdgeOwners = stack.bottomEdgeOwners.concat( [ item ] )
        return
      }
    }
  }
  Component.onDestruction:
  {
    if( pinned_action_bar.ownerStack )
      pinned_action_bar.ownerStack.bottomEdgeOwners = pinned_action_bar.ownerStack.bottomEdgeOwners.filter( ( page ) => page !== pinned_action_bar.ownerPage )
  }
  readonly property real leftMargin: keepsClearOfEdges ? Math.max( c_sideMargin, inset_reader.SafeArea.margins.left ) : 0
  readonly property real rightMargin: keepsClearOfEdges ? Math.max( c_sideMargin, inset_reader.SafeArea.margins.right ) : 0
  /** Above the buttons. */
  readonly property real topPadding: keepsClearOfEdges ? 8 : 0

  /** True while the bar's bottom edge is the window's: the rounded corners are there. Over the keyboard or above a tab bar, not. */
  // **Deliberately the page's bottom edge, not the bar's**: the bar's height is what this decides (a binding loop), and the bar
  // stands on its page's bottom edge. **Every ancestor's y, height and parent read**: mapToItem() alone makes no binding
  // dependency, so a page that moved without changing its height (a window resized into Split View, its columns rebuilt) kept a
  // stale answer.
  readonly property bool atWindowBottom:
  {
    const window_height = Window.height
    const page = pinned_action_bar.parent
    if( !keepsClearOfEdges || Qt.inputMethod.visible || !Window.window || window_height <= 0 || !page || page.height <= 0 )
      return false
    for( let ancestor = page; ancestor; ancestor = ancestor.parent )
      void( ancestor.y + ancestor.height )
    return page.mapToItem( null, 0, page.height ).y >= window_height - 1
  }

  /** The space under the buttons: the inset and the padding, at least c_cornerClearance on a rounded screen's edge. */
  readonly property real bottomSpace: !keepsClearOfEdges ? 0
                                      : roundedScreen && atWindowBottom ? Math.max( bottomInset + c_bottomPadding, c_cornerClearance )
                                                                        : bottomInset + c_bottomPadding

  /** How far a corner arc of radius cuts into a full-width button whose bottom edge is distance above the screen's edge. */
  function cornerIntrusion( radius, distance )
  {
    if( distance >= radius )
      return 0
    const rise = radius - distance
    return radius - Math.sqrt( radius * radius - rise * rise )
  }

  implicitHeight: visible ? button_grid.implicitHeight + topPadding + ( note.length > 0 ? note_label.implicitHeight + button_grid.rowSpacing : 0 ) + bottomSpace : 0

  // The line the safe area is read on: the bar's own bottom edge, full width. **Never under the page's bottom edge**: in a page too
  // low for its content the bar hangs out of it, and what hangs out would be read as inset, the bar grow by it and hang out more,
  // without end.
  Item
  {
    id: inset_reader
    anchors.left: parent.left
    anchors.right: parent.right
    y: pinned_action_bar.parent ? Math.min( pinned_action_bar.height, pinned_action_bar.parent.height - pinned_action_bar.y ) : 0
    height: 0
  }

  GridLayout
  {
    id: button_grid

    /** What the shown buttons need side by side: as many halves as buttons, each as wide as the widest's natural width. */
    readonly property real naturalWidth:
    {
      let widest = 0
      const shown = visibleChildren.length
      for( let i = 0; i < shown; ++i )
        widest = Math.max( widest, visibleChildren[ i ].implicitWidth )
      return shown * widest + Math.max( 0, shown - 1 ) * columnSpacing
    }

    readonly property real available: pinned_action_bar.width - pinned_action_bar.leftMargin - pinned_action_bar.rightMargin
    x: pinned_action_bar.leftMargin + ( available - width ) / 2
    y: pinned_action_bar.topPadding
    width: Math.min( available, pinned_action_bar.readableWidth )
    columns: naturalWidth <= width ? Math.max( 1, visibleChildren.length ) : 1
    columnSpacing: 12
    rowSpacing: 8
    // **Deliberately equal halves**: a pair side by side splits the row evenly, as a phone's dialogs do; by natural width,
    // "OK" would stand narrower than "Cancel" and the filled button read as the lesser one.
    uniformCellWidths: true
  }

  PlainLabel
  {
    id: note_label
    objectName: "pinnedActionBarNote"
    visible: pinned_action_bar.note.length > 0
    x: button_grid.x
    y: button_grid.y + button_grid.height + button_grid.rowSpacing
    width: button_grid.width
    wrapMode: Text.WordWrap
    horizontalAlignment: Text.AlignHCenter
    font.pointSize: theme.fontSizeSmall
    color: theme.textPrimaryColor
    text: pinned_action_bar.note
  }
}
