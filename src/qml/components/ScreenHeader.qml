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
import QtQuick.Layouts

// A tab screen's header: the big bold title on the left, icon buttons
// on the right, and any further rows a screen wants under them (a
// search field, filter pills) as this item's default children. Paints
// theme.headerColor with a 1px divider underneath -- the one surface
// every screen's header shares, so a screen never draws its own chrome.
// Sized by its content; put it in a ColumnLayout with Layout.fillWidth.
Rectangle
{
  id: screen_header

  property string title
  /** Right-side controls, typically IconButtons -- laid out in a row after the title. */
  property alias actions: actions_row.data
  /** Controls before the title, at the leading edge: a selection's Cancel. Empty by default. */
  property alias leading: leading_row.data
  /** Whether leading shows: said by the screen, never read from the controls, whose own visibility follows the row's. */
  property bool leadingShown: false
  /** Anything a screen adds under the title row (search field, filter pills) -- this item's default children, on a band of their own (hasStrip). */
  default property alias content: content_column.data
  /** The least height of the title part, over the strip: the header of the page beside this list (ScreenStack.detailHeaderHeight), so the strip's top line continues that header's bottom line. 0: its own. */
  property real alignedTitleHeight: 0
  /** Something shows under the title row: it sits on a band of the list's colour, a line on top, centred in it. */
  readonly property bool hasStrip: content_column.visibleChildren.length > 0
  /** The title part's own height, without alignedTitleHeight: what a list publishes for the page beside it (ScreenStack.listHeaderHeight). */
  readonly property real naturalTitleHeight: layout.anchors.topMargin + title_row.implicitHeight + layout.spacing
  /** What the strip adds under the title, its padding included. */
  readonly property real contentHeightBelow: hasStrip ? content_column.implicitHeight + 2 * stripPadding + 1 : 0
  /** Where the strip's band begins, its top line the last pixel row above it. */
  readonly property real titleHeight: Math.max( naturalTitleHeight, alignedTitleHeight )
  /**
   * The strip's padding above and below its content, inside the band: with FilterPills' own 2 px of air, 10 px
   * between each line and the pill (compact, the lines never touching the pills), and room for
   * the pills' tap, which reaches up to 6 px past their row.
   */
  readonly property int stripPadding: 8

  implicitHeight: layout.implicitHeight + layout.anchors.topMargin + layout.anchors.bottomMargin
  color: theme.headerColor

  ColumnLayout
  {
    id: layout
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.leftMargin: theme.pageMargin
    anchors.rightMargin: 12
    // Under the status bar / Dynamic Island when this header is the
    // topmost thing on screen (zero anywhere lower down): the header grows
    // by the inset, so headerColor runs to the physical edge while the
    // title row stays clear of it. implicitHeight above sums this margin.
    anchors.topMargin: 8 + screen_header.SafeArea.margins.top
    anchors.bottomMargin: screen_header.hasStrip ? screen_header.stripPadding + 1 : 10 // + 1: the header's bottom line
    spacing: 10
    z: 1 // over the strip's band

    RowLayout
    {
      id: title_row
      Layout.fillWidth: true
      spacing: 4

      RowLayout
      {
        id: leading_row
        spacing: 0
        visible: screen_header.leadingShown
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: screen_header.title
        horizontalAlignment: Text.AlignLeft // leading edge: mirrored right-to-left, whatever the text's own script
        font.pointSize: theme.fontSizeTitle
        font.bold: true
        color: theme.textPrimaryColor
        elide: Text.ElideRight
      }

      RowLayout
      {
        id: actions_row
        spacing: 0
      }
    }

    ColumnLayout
    {
      id: content_column
      Layout.fillWidth: true
      // Down to the band, then its padding: the strip's content in the band's middle.
      Layout.topMargin: screen_header.hasStrip ? screen_header.titleHeight - screen_header.naturalTitleHeight + screen_header.stripPadding : 0
      Layout.rightMargin: 4
      spacing: 10
    }
  }

  // **Deliberately a band of the list's colour with a line on top**: beside an
  // open chat the strip reads as a piece added under the title, and its line
  // is the chat header's bottom line carried across the list.
  Rectangle
  {
    objectName: "screenHeaderStrip"
    visible: screen_header.hasStrip
    y: screen_header.titleHeight - 1
    width: parent.width
    height: parent.height - y
    color: theme.backgroundColor
    Accessible.ignored: true

    Rectangle
    {
      width: parent.width
      height: 1
      color: theme.dividerColor
    }
  }

  Rectangle
  {
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    color: theme.dividerColor
    z: 1
  }
}
