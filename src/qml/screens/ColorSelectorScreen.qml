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
import "../components"

// Full-screen color swatch grid over appController.availableColors (all of
// ColorPalette::all(), see AppController.h) -- pushed onto Shell.qml's
// shared StackView from wherever a small color-square preview is tapped
// (the profile's own color, a group's color): one grid for both rather
// than a copy inline in each.
//
// Callback shape, not a return value: a pushed StackView item can't hand
// anything back the way a function call would, so the caller passes both
// the color to preselect and a plain JS callback function as push
// properties -- exactly like ChatsScreen.qml already passes chatId/chatTitle
// to ConversationScreen.qml. onColorPicked fires once, then this screen
// pops itself: one tap both selects and navigates back, per spec.
Item
{
  id: color_selector_screen

  property string currentColorHex: ""
  property var onColorPicked: null

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Choose a color" )
      onBackRequested: color_selector_screen.StackView.view.back()
    }

    // 56px cells with a 44px swatch: the swatch itself is the touch
    // target (theme.touchTargetSize). The selected one wears a ring in
    // the text color -- readable on any swatch, in either theme, unlike
    // an accent ring on a blue swatch.
    GridView
    {
      id: color_grid_view
      Layout.fillWidth: true
      Layout.maximumWidth: color_selector_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      Layout.margins: 12
      clip: true
      cellWidth: 56
      cellHeight: 56
      model: appController.availableColors

      delegate: Item
      {
        width: color_grid_view.cellWidth
        height: color_grid_view.cellHeight

        Rectangle
        {
          anchors.centerIn: parent
          width: theme.touchTargetSize
          height: theme.touchTargetSize
          radius: width / 2
          color: modelData
          border.width: color_selector_screen.currentColorHex === modelData ? 3 : 1
          border.color: color_selector_screen.currentColorHex === modelData ? theme.textPrimaryColor : theme.colorSwatchBorderColor

          Icon
          {
            anchors.centerIn: parent
            visible: color_selector_screen.currentColorHex === modelData
            name: "check"
            size: 20
            color: "#FFFFFF" // on a saturated swatch, in both themes -- swatch content, not theme
          }

          MouseArea
          {
            anchors.fill: parent
            onClicked:
            {
              if( color_selector_screen.onColorPicked )
                color_selector_screen.onColorPicked( modelData );
              color_selector_screen.StackView.view.back();
            }
          }
        }
      }
    }
  }
}
