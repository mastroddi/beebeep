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
import "../components/PresenceText.js" as PresenceText

// When this computer says Away by itself -- pushed from
// SettingsPrivacyScreen.qml (Presence/AwayAfterMinutes): after some minutes
// nobody used it, or at once while its screen is locked; Never turns it off.
// A computer only: a phone has no such row. Applies instantly on tap.
Item
{
  id: away_after_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Away when not in use" )
      onBackRequested: away_after_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, away_after_screen.StackView.view?.readableWidth ?? parent.width )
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
          text: qsTr( "Your contacts see you as away when nobody has used this computer for a while, or while its screen is locked. Using it again ends it at once." )
        }

        SettingsSection
        {
          Layout.fillWidth: true

          Repeater
          {
            model: appController.awayAfterMinutesChoices

            ChoiceRow
            {
              required property int modelData
              objectName: "awayAfter" + modelData
              title: PresenceText.awayAfter( modelData )
              isDefault: modelData === 10
              checked: appController.awayAfterMinutes === modelData
              onClicked: appController.updateAwayAfterMinutes( modelData )
            }
          }
        }
      }
    }
  }
}
