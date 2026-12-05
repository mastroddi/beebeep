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

// Who is told our presence status (Busy, In a call, Away) -- pushed from
// SettingsPrivacyScreen.qml (Privacy/ShareStatusWith). My contacts is the
// default; Nobody tells no one, and whoever was told Busy is told Available
// at once. Deliberately no "Everyone": a status says when you are at your
// desk. Applies instantly on tap.
Item
{
  id: status_share_screen

  readonly property bool contacts: appController.statusSharedWithContacts

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Who sees my status" )
      onBackRequested: status_share_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, status_share_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: appController.awayByItself ? qsTr( "Whether you are busy, in a call or away:" ) : qsTr( "Whether you are busy or in a call:" )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            objectName: "statusShareContacts"
            title: qsTr( "My contacts" )
            description: qsTr( "People who count as your contacts where you meet them." )
            isDefault: true
            checked: status_share_screen.contacts
            onClicked: appController.updateStatusShare( true )
          }

          ChoiceRow
          {
            objectName: "statusShareNobody"
            title: qsTr( "Nobody" )
            description: qsTr( "You always look available." )
            checked: !status_share_screen.contacts
            onClicked: appController.updateStatusShare( false )
          }
        }
      }
    }
  }
}
