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

// The businesses blocked over Bluetooth, pushed from SettingsPrivacyScreen.qml's
// row of the same title: each under the name its announcement carried when
// it was blocked, its key's short fingerprint under it (two businesses may
// share a name), and a visible Unblock. Shaped as WhatsApp's Privacy >
// "Blocked contacts", the action on the row rather than behind a tap.
// **No confirmation to unblock**: nothing is lost, and the business can be
// blocked again from its next announcement.
Item
{
  id: blocked_businesses_screen
  objectName: "blockedBusinessesScreen"

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Blocked businesses" )
      onBackRequested: blocked_businesses_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, blocked_businesses_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: appController.blockedBusinesses.length > 0
                ? qsTr( "Their announcements over Bluetooth are not shown in BEEP. Block a business from the menu of one of its announcements." )
                : qsTr( "No blocked businesses. Block a business from the menu of one of its announcements in BEEP." )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: appController.blockedBusinesses.length > 0

          Repeater
          {
            model: appController.blockedBusinesses

            delegate: SettingsRow
            {
              id: business_row
              required property var modelData
              objectName: "blockedBusinessRow"
              iconName: "block"
              // No name kept: the fingerprint is its name.
              title: modelData.name.length > 0 ? modelData.name : modelData.fingerprint
              subtitle: modelData.name.length > 0 ? modelData.fingerprint : ""
              trailing: ActionButton
              {
                objectName: "unblockBusinessButton"
                //: A button that lets a business's announcements over Bluetooth show again.
                text: qsTr( "Unblock" )
                Accessible.name: qsTr( "Unblock %1" ).arg( business_row.title )
                onClicked: appController.unblockBusiness( business_row.modelData.id )
              }
            }
          }
        }
      }
    }
  }
}
