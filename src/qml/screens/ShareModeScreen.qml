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

// Who may fetch the extended profile details -- pushed from
// SettingsPrivacyScreen.qml (Privacy/ShareProfileWith). Contacts only is
// the default; Everyone is for someone who wants every passer-by to see
// it. Applies instantly on tap.
Item
{
  id: share_mode_screen

  readonly property bool contactsOnly: appController.profileShareContactsOnly

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Profile details" )
      onBackRequested: share_mode_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, share_mode_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        PlainLabel
        {
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          //: The sentence ends with a colon: the choice follows on its own line.
          text: qsTr( "Your name, color and photo are visible to everyone. Email, phone number, location and the rest of your profile:" )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            title: qsTr( "Only my contacts" )
            description: qsTr( "People who count as your contacts where you meet them." )
            isDefault: true
            checked: share_mode_screen.contactsOnly
            onClicked: appController.updateShareMode( true )
          }

          ChoiceRow
          {
            title: qsTr( "Everyone" )
            description: qsTr( "Anyone on the same network, useful for a shop or a reception desk." )
            checked: !share_mode_screen.contactsOnly
            onClicked: appController.updateShareMode( false )
          }
        }
      }
    }
  }
}
