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

// How far this person's BEEPs travel over Bluetooth, pushed from
// SettingsPrivacyScreen.qml's row of the same title: one choice, never a
// number -- Near, Normal or Far, 1, 3 or 5 relays after the sender's own
// radio (meshPublicBeepHopLimit), which also bounds what this device passes
// on of others' BEEPs. Shaped as the page beside it, "Who can recognize
// me": the page's title is the row's question, the choices under it.
// Applies instantly on tap. A call for help is not this page's: it always
// travels as far as BeeBEEP lets one, and the intro says so.
Item
{
  id: beep_distance_screen
  objectName: "beepDistanceScreen"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      // The row's question, split: whole, it is wider than a phone's header.
      title: qsTr( "How far your BEEPs travel" )
      subtitle: qsTr( "Over Bluetooth" )
      onBackRequested: beep_distance_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, beep_distance_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: qsTr( "Over Bluetooth, a BEEP is passed on from device to device. The further it goes, the more people read it, and the more of everyone's airtime it takes. Your device passes on others' BEEPs as far as you choose here. A call for help always travels as far as it can." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: [
              { choice: "Near", title: qsTr( "Near" ),
                description: qsTr( "Passed on once: the people around you." ) },
              { choice: "Normal", title: qsTr( "Normal" ),
                description: qsTr( "Passed on three times." ) },
              { choice: "Far", title: qsTr( "Far" ),
                description: qsTr( "Passed on five times: further, and more airtime." ) }
            ]

            delegate: ChoiceRow
            {
              objectName: "beepDistance" + modelData.choice + "Row"
              title: modelData.title
              description: modelData.description
              isDefault: modelData.choice === "Normal"
              checked: appController.beepDistanceOverBluetooth === modelData.choice
              onClicked: appController.updateBeepDistanceOverBluetooth( modelData.choice )
            }
          }
        }
      }
    }
  }
}
