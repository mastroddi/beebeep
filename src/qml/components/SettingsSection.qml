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

// One titled group of settings: a small uppercase caption, then a
// surface card holding this item's default children stacked with no
// spacing -- SettingsRow/ChoiceRow, or any Item that knows how to sit
// in a card (a password field, an Apply/Restore row). Rows draw their
// own bottom divider; this section switches it off on whichever visible
// row is last, so the card never ends on a line, and re-evaluates
// whenever a row appears or disappears (the password field only exists
// while its switch is on). It also tells a row whether it is the first
// visible one (firstInCard), so a lit or pressed row takes the card's
// rounded corners, and draws the card's border over the rows, never under
// a lit one.
ColumnLayout
{
  id: settings_section

  property string title
  default property alias rows: card_column.data

  spacing: 8

  /**
   * @brief A row of the card appeared or disappeared: its dividers again.
   *
   * **Deliberately a signal between the rows and updateDividers()**: a bare
   * function hooked with visibleChanged.connect() runs inside whatever
   * binding made the row change, and the rows it reads become that
   * binding's own inputs -- on a page being built, a binding whose first
   * evaluation shows or hides a row (a group's rules note) then sees its
   * own writes to the dividers as a binding loop. A signal handler is
   * evaluated on its own, the same moment, with nothing captured.
   */
  signal rowVisibilityChanged()
  onRowVisibilityChanged: settings_section.updateDividers()

  function updateDividers()
  {
    // While the screen is torn down (a quit with a page pushed over this one)
    // the rows still hide, and each hidden row's visibleChanged hook lands
    // here after this component's ids are gone: card_column reads null then.
    // Nothing is left to draw, so there is nothing to do.
    if( !card_column )
      return
    var first_visible = null
    var last_visible = null
    for( var i = 0; i < card_column.children.length; ++i )
    {
      var child = card_column.children[ i ]
      if( child.showDivider === undefined )
        continue
      if( !child.dividerHooked )
      {
        child.dividerHooked = true
        child.visibleChanged.connect( settings_section.rowVisibilityChanged )
      }
      child.showDivider = true
      if( child.firstInCard !== undefined )
        child.firstInCard = false
      if( child.visible )
      {
        if( !first_visible )
          first_visible = child
        last_visible = child
      }
    }
    if( last_visible )
      last_visible.showDivider = false
    if( first_visible && first_visible.firstInCard !== undefined )
      first_visible.firstInCard = true
  }

  Component.onCompleted: updateDividers()

  PlainLabel
  {
    objectName: "settingsSectionTitle"
    visible: settings_section.title.length > 0
    // The column's width, wrapped: a long title ("Aggiungi un utente dal
    // suo indirizzo" at a large text size) would otherwise keep its whole
    // length and widen every page holding it past the window.
    Layout.fillWidth: true
    Layout.leftMargin: 14
    Layout.rightMargin: 14
    wrapMode: Text.Wrap // a person's name in it may be one long word
    text: settings_section.title
    font.pointSize: theme.fontSizeCaption
    font.bold: true
    font.capitalization: Font.AllUppercase
    font.letterSpacing: 0.6
    color: theme.textSecondaryColor
  }

  Rectangle
  {
    Layout.fillWidth: true
    implicitHeight: card_column.implicitHeight
    radius: theme.cardRadius
    color: theme.surfaceColor
    border.width: 1
    border.color: theme.dividerColor
    clip: true

    ColumnLayout
    {
      id: card_column
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      spacing: 0

      onChildrenChanged: settings_section.updateDividers()
    }

    // The border again, over the rows: a lit row's ground stops under it.
    Rectangle
    {
      anchors.fill: parent
      radius: theme.cardRadius
      color: "transparent"
      border.width: 1
      border.color: theme.dividerColor
    }
  }
}
