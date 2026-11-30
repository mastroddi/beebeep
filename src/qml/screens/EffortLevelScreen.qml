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

// The effort level, pushed from SettingsNetworkScreen.qml's "Network effort"
// row in the Network section: how much this device pays for itself on
// the network -- its keepalive budget and its connection budget, a
// preset of the two. Normal / High / Max with one line each, applied on
// tap and saved as [Network] EffortLevel. No "Unlimited". When an
// administrator set the budgets in beebeep.rc
// (appController.effortLevelManaged) the page only says so: "Custom
// (managed)" is the administrator's channel, a user can neither choose
// it nor leave it. Not shown on a light node (not built yet).
Item
{
  id: effort_level_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Network effort" )
      onBackRequested: effort_level_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, effort_level_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: qsTr( "How much this device does to stay in touch with everyone on the network. More effort notices sooner that someone has left, and costs more traffic." )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: !appController.effortLevelManaged

          Repeater
          {
            model: [
              { level: "Normal", title: qsTr( "Normal" ), description: qsTr( "For most offices." ) },
              { level: "High", title: qsTr( "High" ),
                //: LAN is a local network; a wired desktop is a computer on a cable, not Wi-Fi.
                description: qsTr( "A busy LAN on a wired desktop." ) },
              { level: "Max", title: qsTr( "Max" ),
                //: 'Idle traffic' is the network traffic the app sends when nobody is writing.
                description: qsTr( "A wired desktop only: five times the idle traffic." ) }
            ]

            delegate: ChoiceRow
            {
              title: modelData.title
              description: modelData.description
              isDefault: modelData.level === "Normal"
              checked: appController.effortLevel === modelData.level
              onClicked: appController.setEffortLevel( modelData.level )
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: appController.effortLevelManaged

          ChoiceRow
          {
            //: 'Managed' means set by the administrator.
            objectName: "effortLevelManagedRow"
            title: qsTr( "Custom (managed)" )
            checked: true
            lockedByAdministrator: true
          }
        }
      }
    }
  }
}
