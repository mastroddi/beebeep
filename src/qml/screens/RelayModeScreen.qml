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

// The relay-mode choice, pushed from SettingsNetworkScreen.qml's "Relay
// messages for others" row: who this installation forwards relay
// envelopes for. The three options with their full explanations live
// here, on their own page, so the Settings list itself stays one short
// row per setting; the platform default (appController.defaultRelayMode)
// is tagged so a user who changed it can find the way back. Applies
// instantly on tap, like every other toggle in Settings.
Item
{
  id: relay_mode_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Relay messages for others" )
      onBackRequested: relay_mode_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, relay_mode_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: qsTr( "When two people can't reach each other directly, their messages can pass through you. They are never shown on this device, but relaying uses some battery and data." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: [
              { mode: "Everyone", title: qsTr( "For everyone" ),
                description: qsTr( "Anyone on the network can reach others through you." ) },
              { mode: "ContactsOnly", title: qsTr( "Only for my contacts" ),
                description: qsTr( "Only when the sender or the recipient is one of your contacts or shares a group with you." ) },
              { mode: "Off", title: qsTr( "Never" ),
                description: qsTr( "Nobody passes through you. Your own messages can still pass through others." ) }
            ]

            delegate: ChoiceRow
            {
              title: modelData.title
              description: modelData.description
              isDefault: modelData.mode === appController.defaultRelayMode
              checked: appController.localRelayMode === modelData.mode
              onClicked: appController.updateRelayMode( modelData.mode )
            }
          }
        }
      }
    }
  }
}
