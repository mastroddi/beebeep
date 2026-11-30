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

// Shown by Main.qml instead of Shell/FirstRunScreen whenever
// appController.identityUnavailable is true -- DatabaseRecoveryScreen's
// sibling. The database opened, but this installation's identity key
// could not be read from the secret store (a locked keyring, a declined
// OS prompt): without it no connection can prove who this user is, so
// the network stays down rather than running under a key made up for
// this session, which every peer would see as a key change. Nothing to
// act on here: the way out is the keyring, then a restart.
Item
{
  id: identity_unavailable_screen

  // Same safe-area handling as DatabaseRecoveryScreen.qml.
  Flickable
  {
    anchors.fill: parent
    anchors.leftMargin: identity_unavailable_screen.SafeArea.margins.left
    anchors.rightMargin: identity_unavailable_screen.SafeArea.margins.right
    contentWidth: width
    contentHeight: content_column.implicitHeight + 48 + identity_unavailable_screen.SafeArea.margins.top + identity_unavailable_screen.SafeArea.margins.bottom
    clip: true

    ColumnLayout
    {
      id: content_column
      x: 16
      y: 24 + identity_unavailable_screen.SafeArea.margins.top
      width: parent.width - 32
      spacing: 18

      Rectangle
      {
        Layout.alignment: Qt.AlignHCenter
        width: 72
        height: 72
        radius: 36
        color: theme.warningBannerColor

        Icon
        {
          anchors.centerIn: parent
          name: "lock"
          size: 34
          color: theme.warningColor
        }
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        text: qsTr( "Can't read your identity key" )
        font.bold: true
        font.pointSize: theme.fontSizeTitle
        color: theme.textPrimaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }

      PlainLabel
      {
        Layout.fillWidth: true
        Layout.topMargin: -8
        text: qsTr( "%1 can't read the key that proves who you are to your contacts from this system's keyring, so it won't connect to anyone. Unlock the keyring (or allow %1 to use it), then restart %1." ).arg( Qt.application.name )
        color: theme.textSecondaryColor
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
      }
    }
  }
}
