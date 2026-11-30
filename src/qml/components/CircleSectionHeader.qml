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

// One circle's header in the Users list grouped by circle
// (ContactsScreen.qml, UserCircleSectionModel): the circle's icon, its
// name, how many people are listed under it, and a chevron that folds the
// section away and opens it again -- a touch anywhere on the row. "Others"
// (a relay, someone sharing no circle with us) has no circle icon.
//
// **Folded or open is said once**: the chevron for the eye, Accessible.
// expanded for a screen reader -- the name never changes with it.
AbstractButton
{
  id: circle_section_header

  /** The circle's name, or "Others". */
  property string title
  /** The people listed under it now, the search and the pill applied. */
  property int count: 0
  /** False for "Others": no circle icon. */
  property bool isCircle: true
  /** Its rows folded away. */
  property bool folded: false

  Accessible.role: Accessible.Button
  Accessible.name: qsTr( "%1, %n person(s)", "", circle_section_header.count ).arg( circle_section_header.title )
  Accessible.focusable: true
  Accessible.expandable: true
  Accessible.expanded: !circle_section_header.folded
  Accessible.onPressAction: circle_section_header.clicked()

  implicitHeight: Math.max( 44, header_row.implicitHeight + 16 )
  focusPolicy: Qt.TabFocus
  leftPadding: theme.pageMargin
  rightPadding: theme.pageMargin

  background: Rectangle
  {
    color: circle_section_header.down ? theme.accentSoftColor : theme.backgroundColor

    Rectangle
    {
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      height: 1
      color: theme.dividerColor
    }
  }

  contentItem: RowLayout
  {
    id: header_row
    spacing: 10

    Icon
    {
      // Folded, it points along the reading direction; open, down.
      name: circle_section_header.folded ? "chevron-right" : "chevron-down"
      mirrorInRtl: true
      size: 16
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }

    Icon
    {
      visible: circle_section_header.isCircle
      name: "circle"
      size: 18
      color: theme.accentColor
      Accessible.ignored: true
    }

    PlainLabel
    {
      Layout.fillWidth: true
      text: circle_section_header.title
      font.pointSize: theme.fontSizeCaption
      font.bold: true
      font.capitalization: Font.AllUppercase
      font.letterSpacing: 0.6
      color: theme.textSecondaryColor
      elide: Text.ElideRight
      Accessible.ignored: true
    }

    PlainLabel
    {
      text: circle_section_header.count
      font.pointSize: theme.fontSizeCaption
      font.weight: Font.DemiBold
      color: theme.textSecondaryColor
      Accessible.ignored: true
    }
  }

  // The keyboard's focus (a tap never gives it): a ring inside the row in
  // the accent colour, 3:1 against the list in both themes.
  Rectangle
  {
    objectName: "focusRing"
    visible: circle_section_header.visualFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }
}
