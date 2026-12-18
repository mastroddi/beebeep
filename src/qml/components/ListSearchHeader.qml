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
// Deliberately no QtQuick.Controls here: its own SearchField (Qt 6.10) would
// win over ours, SearchField.qml of this folder.

// A list's search field that appears only when the list needs it. Meant as a
// ListView's header, so it lives above the first row and scrolls with the
// list. Shown while open or while it holds a filter; "needed" -- the rows
// taller than the viewport, never a row count -- is what makes the screen
// offer the magnifier (a computer's: a phone or a tablet pulls). Opened by
// reveal(): the header magnifier, typing while the list has focus (the
// first character goes in), Ctrl+F / Cmd+F (appActions.find), and pulling
// past the top of the list. Hidden again when
// emptied and the list is scrolled down, or when it loses focus empty.
// **Deliberately not the rebound**: the list springing back from a pull is
// a downward movement too, and the pull that opened the field must not be
// the one that closes it -- so the movement a pull's release starts never
// counts as "scrolled down".
// Scroll gestures are read from Flickable's dragging and velocities, never
// contentY, which also shifts as a layout side effect of content loading in.
// **below**: what heads the list under the field and scrolls away with it
// (the Chats list's tip), there whether the field is shown or not; "needed"
// leaves it out, as the field, since the header's height counts both.
Item
{
  id: list_search_header

  /** The ListView this header searches (ListView.view where it is the header). */
  required property var list
  property alias text: search_field.text
  property alias placeholderText: search_field.placeholderText
  /** Items under the field, at the head of the list, scrolling with it. */
  property alias below: below_column.data

  /** The list is searched from a field over it (PinnedSearchField.qml): this one never shows, whatever is pulled. */
  property bool replaced: false
  onReplacedChanged: if( replaced ) close()

  property bool open: false
  readonly property bool shown: !replaced && ( open || search_field.text.length > 0 )
  readonly property bool needed: !!list && ( list.contentHeight - height ) > list.height

  /** Pulled this far past the top, in pixels, the field opens. */
  readonly property real pullToRevealDistance: 48

  /** True from a release past the top until that movement ends: the list springing back, not scrolled by the person. */
  property bool reboundingFromPull: false

  width: list ? list.width : 0
  /** The field's own part of the header: none while it is closed. */
  readonly property real fieldHeight: shown ? search_field.implicitHeight + 16 : 0

  height: fieldHeight + below_column.height
  clip: true

  function reveal( first_text )
  {
    list_search_header.open = true
    if( first_text && first_text.length > 0 )
      search_field.insert( search_field.cursorPosition, first_text )
    search_field.forceActiveFocus()
    // A position set, not a scroll read: the header sits above the first
    // row, where positionViewAtBeginning() does not go.
    Qt.callLater( function() { if( list_search_header.list ) list_search_header.list.contentY = list_search_header.list.originY } )
  }

  /** Empties the field and closes it: a filter is never left in force out of sight. */
  function close()
  {
    search_field.text = ""
    list_search_header.open = false
  }

  function closeIfEmpty()
  {
    if( search_field.text.length === 0 )
      list_search_header.open = false
  }

  // enter: nothing to press: the list filters as it is typed
  SearchField
  {
    id: search_field
    objectName: "listSearchField"
    visible: list_search_header.shown
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.leftMargin: theme.pageMargin
    anchors.rightMargin: theme.pageMargin
    anchors.topMargin: 8

    onActiveFocusChanged:
    {
      if( !activeFocus )
        list_search_header.closeIfEmpty()
    }
    Keys.onEscapePressed:
    {
      list_search_header.close()
      list_search_header.list.forceActiveFocus()
    }
  }

  Column
  {
    id: below_column
    anchors.left: parent.left
    anchors.right: parent.right
    y: list_search_header.fieldHeight
  }

  Connections
  {
    target: list_search_header.list
    ignoreUnknownSignals: true

    // Pulling past the top: a real drag, measured by the overshoot.
    function onVerticalOvershootChanged()
    {
      if( list_search_header.list.dragging
          && list_search_header.list.verticalOvershoot < -list_search_header.pullToRevealDistance )
        list_search_header.open = true
    }

    // A finger let go past the top: what follows is the rebound.
    function onDraggingChanged()
    {
      list_search_header.reboundingFromPull = !list_search_header.list.dragging
          && list_search_header.list.verticalOvershoot < 0
    }

    function onMovementEnded()
    {
      list_search_header.reboundingFromPull = false
    }

    // Scrolling down, empty and unfocused: it goes again.
    function onVerticalVelocityChanged()
    {
      if( list_search_header.open && !list_search_header.reboundingFromPull
          && list_search_header.list.moving && list_search_header.list.verticalVelocity > 0
          && search_field.text.length === 0 && !search_field.activeFocus )
        list_search_header.open = false
    }
  }
}
