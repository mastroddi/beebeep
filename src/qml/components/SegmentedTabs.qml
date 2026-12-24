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

// Two or three tabs side by side in one track, the chosen one raised on
// it: the same field under each, read another way ("User / Network" on the
// "Add users" page).
//
// Each tab is a button to the assistive tools, named by its word and said on
// or off, as NavTab and for its reason; Tab reaches each in the visual order, Space or Enter picks it,
// the focus drawn only for the keyboard. The chosen one differs by its
// ground, its outline and its weight, never by the colour alone. At a size
// of text where the words do not fit, they wrap and the track grows.
Rectangle
{
  id: segmented_tabs

  /** One map per tab, in order: `text` and `iconName`. */
  property var tabs: []
  property int currentIndex: 0

  /** The person chose index: whoever owns the choice sets currentIndex. */
  signal picked( int index )

  Layout.fillWidth: true
  implicitHeight: tabs_row.implicitHeight + 6
  radius: 10
  color: theme.backgroundColor
  border.width: 1
  border.color: theme.dividerColor
  Accessible.role: Accessible.PageTabList

  RowLayout
  {
    id: tabs_row
    anchors.fill: parent
    anchors.margins: 3
    spacing: 2

    Repeater
    {
      model: segmented_tabs.tabs.length

      delegate: AbstractButton
      {
        id: tab

        required property int index

        readonly property var tabData: segmented_tabs.tabs[ index ]
        readonly property bool chosen: index === segmented_tabs.currentIndex

        objectName: "segmentedTab" + index
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1 // equal shares, whatever their words
        implicitHeight: Math.max( theme.touchTargetSize, tab_row.implicitHeight + 12 )
        padding: 0
        text: tabData.text
        focusPolicy: Qt.StrongFocus
        // The button's own state, not Accessible.checked: Qt tells Windows this one alone.
        checkable: true
        autoExclusive: true
        checked: tab.chosen
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.focusable: true
        Accessible.onPressAction: tab.clicked()
        Keys.onReturnPressed: tab.clicked()
        Keys.onEnterPressed: tab.clicked()
        onClicked: segmented_tabs.picked( tab.index )

        background: Rectangle
        {
          radius: 8
          color: tab.chosen ? theme.surfaceColor : tab.down ? theme.accentSoftColor : "transparent"
          border.width: tab.visualFocus ? 2 : tab.chosen ? 1 : 0
          border.color: tab.visualFocus ? theme.accentColor : theme.dividerColor
        }

        contentItem: Item
        {
          implicitHeight: tab_row.implicitHeight

          Row
          {
            id: tab_row
            anchors.centerIn: parent
            spacing: 8

            Icon
            {
              id: tab_icon
              anchors.verticalCenter: parent.verticalCenter
              name: tab.tabData.iconName
              size: 18
              color: tab.chosen ? theme.accentColor : theme.textSecondaryColor
              Accessible.ignored: true
            }

            PlainLabel
            {
              anchors.verticalCenter: parent.verticalCenter
              width: Math.min( Math.ceil( implicitWidth ), tab.width - tab_icon.width - tab_row.spacing - 16 )
              text: tab.text
              wrapMode: Text.Wrap
              font.weight: tab.chosen ? Font.Bold : Font.Medium
              color: tab.chosen ? theme.accentColor : theme.textSecondaryColor
              Accessible.ignored: true // the tab's name
            }
          }
        }
      }
    }
  }
}
