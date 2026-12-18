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

// Who can recognise this device over Bluetooth, pushed from
// SettingsPrivacyScreen.qml's row of the same title: whose phone or
// computer, one hop away, can tell that this device is theirs -- a slot in
// the presence it serves, and its name on a link that no search opened.
// Shaped as WhatsApp's Privacy > "Last seen and online": the page's title
// is the row's question, the value under it the choice. "Everyone", a
// phone's and a tablet's default, lets whoever searches nearby find this
// device; the line on top follows the choice, since with the other three a
// stranger learns only that a BeeBEEP device is around, and gives way to
// BluetoothFoundNote while "Bluetooth always on" is off. Applies instantly on tap, like every
// other choice in Settings.
Item
{
  id: bluetooth_recognition_screen
  objectName: "bluetoothRecognitionScreen"

  // The choice marked as the default: this device's own.
  property string defaultChoice: appController.bluetoothRecognisedByDefault

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      // The row's question, split: whole, it is wider than a phone's header.
      title: qsTr( "Who can recognize me" )
      subtitle: qsTr( "Over Bluetooth" )
      onBackRequested: bluetooth_recognition_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, bluetooth_recognition_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        // One paragraph on top, always a true one: the intro speaks of a
        // device on the air whenever BeeBEEP is open, so with "Bluetooth
        // always on" off the note takes its place.
        BluetoothFoundNote
        {
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
        }

        Label
        {
          objectName: "bluetoothRecognitionIntro"
          visible: appController.bluetoothAlwaysOn
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: appController.bluetoothRecognisedBy === "Everyone"
            ? qsTr( "While BeeBEEP is open, whoever searches near you over Bluetooth finds you, even without Wi-Fi." )
            : qsTr( "While BeeBEEP is open, the people you choose can tell you are near, with no connection and no Wi-Fi. Anyone else only sees that a BeeBEEP device is around, never who." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: [
              { choice: "Everyone", title: qsTr( "Everyone" ),
                description: qsTr( "Anyone who searches near you finds you and sees your name. They do not become a contact." ) },
              { choice: "Contacts", title: qsTr( "Only my contacts" ),
                description: qsTr( "People who count as your contacts where you meet them." ) },
              { choice: "ContactsAndGroupMembers", title: qsTr( "My contacts and group members" ),
                description: qsTr( "Also the people who share a group with you." ) },
              { choice: "Nobody", title: qsTr( "Nobody" ),
                description: qsTr( "Your contacts nearby reach you over Bluetooth only through a search." ) }
            ]

            delegate: ChoiceRow
            {
              objectName: "bluetoothRecognition" + modelData.choice + "Row"
              title: modelData.title
              description: modelData.description
              isDefault: modelData.choice === bluetooth_recognition_screen.defaultChoice
              checked: appController.bluetoothRecognisedBy === modelData.choice
              onClicked: appController.updateBluetoothRecognisedBy( modelData.choice )
            }
          }
        }
      }
    }
  }
}
