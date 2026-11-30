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

// One place on the network question: a coloured tile with the place's
// icon, the place and its examples, a chevron. One tap answers. Picked, the
// tile turns green with a check (the answer seen taken) -- the word stays,
// so the colour never says it alone.
AbstractButton
{
  id: place_row

  property string title
  property string examples
  /** File stem under assets/icons/ for the tile. */
  property string iconName
  property color tileColor: theme.accentSoftColor
  property color iconColor: theme.accentColor
  /** The answer taken: the tile green with a check. */
  property bool picked: false
  /** Managed by the card -- off on its last row. */
  property bool showDivider: true

  Layout.fillWidth: true
  implicitHeight: Math.max( theme.touchTargetSize + 8, content_row.implicitHeight + 16 )
  padding: 0
  focusPolicy: Qt.StrongFocus
  background: null
  Accessible.role: Accessible.Button
  Accessible.name: place_row.title
  Accessible.description: place_row.examples
  Accessible.focusable: true
  Accessible.onPressAction: place_row.clicked()
  Keys.onReturnPressed: place_row.clicked()
  Keys.onEnterPressed: place_row.clicked()

  Rectangle
  {
    anchors.fill: parent
    color: place_row.down ? theme.accentSoftColor : "transparent"
  }

  RowLayout
  {
    id: content_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    spacing: 12

    Rectangle
    {
      objectName: "placeTile"
      Layout.preferredWidth: 38
      Layout.preferredHeight: 38
      Layout.alignment: Qt.AlignVCenter
      radius: 11
      color: place_row.picked ? theme.successColor : place_row.tileColor
      Accessible.ignored: true

      Behavior on color { ColorAnimation { duration: 200 } }

      Icon
      {
        anchors.centerIn: parent
        name: place_row.picked ? "check" : place_row.iconName
        size: 20
        color: place_row.picked ? theme.textOnAccentColor : place_row.iconColor
      }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 1

      PlainLabel
      {
        Layout.fillWidth: true
        text: place_row.title
        Accessible.ignored: true // the row's name
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: place_row.examples
        Accessible.ignored: true // the row's description
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
      }
    }

    Icon
    {
      Layout.alignment: Qt.AlignVCenter
      name: "chevron-right"
      size: 18
      color: theme.textSecondaryColor
      mirrorInRtl: true
    }
  }

  Rectangle
  {
    visible: place_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    color: theme.dividerColor
  }

  // The keyboard's focus (a tap never gives it), as on the settings rows.
  Rectangle
  {
    objectName: "focusRing"
    visible: place_row.visualFocus
    anchors.fill: parent
    anchors.margins: 2
    radius: 4
    color: "transparent"
    border.width: 2
    border.color: theme.accentColor
  }
}
