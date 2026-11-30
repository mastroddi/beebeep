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

// How many earlier BEEPs this person takes and hands on over Bluetooth,
// pushed from SettingsPrivacyScreen.qml's row of the same title: one choice
// of four -- None, 5, 10 or 20 (meshSquareHistoryBeeps) -- and the same number
// both ways. None neither asks nor hands on. Shaped as "How far your BEEPs
// travel" beside it; applies instantly on tap.
Item
{
  id: earlier_beeps_screen
  objectName: "earlierBeepsScreen"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      // The row's title, split: whole, it is wider than a phone's header.
      title: qsTr( "Earlier BEEPs" )
      subtitle: qsTr( "Over Bluetooth" )
      onBackRequested: earlier_beeps_screen.StackView.view.back()
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, earlier_beeps_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "When you meet someone over Bluetooth, you hand each other the BEEPs of the last quarter of an hour that the other missed, a few at a time. Choose how many at most: the same number both ways." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: [
              { beeps: 0, name: "None", title: qsTr( "None" ),
                description: qsTr( "You don't ask for earlier BEEPs, and you don't hand yours on." ) },
              { beeps: 5, name: "5", title: qsTr( "Up to 5" ),
                description: qsTr( "The fewest: the least airtime." ) },
              { beeps: 10, name: "10", title: qsTr( "Up to 10" ),
                description: qsTr( "A few minutes of a lively room." ) },
              { beeps: 20, name: "20", title: qsTr( "Up to 20" ),
                description: qsTr( "The most: more airtime when you meet someone." ) }
            ]

            delegate: ChoiceRow
            {
              objectName: "earlierBeeps" + modelData.name + "Row"
              title: modelData.title
              description: modelData.description
              isDefault: modelData.beeps === 10
              checked: appController.earlierBeepsOverBluetooth === modelData.beeps
              onClicked: appController.updateEarlierBeepsOverBluetooth( modelData.beeps )
            }
          }
        }
      }
    }
  }
}
