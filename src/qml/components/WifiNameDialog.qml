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

// BeeBEEP's own sentence before Android's question for the precise
// location, the one way the phone reads the Wi-Fi's name (WifiNameAccess):
// shown after the person called a network private, in the welcome and from
// Settings > Networks. **Asked on what it gives** -- the Wi-Fi recognised
// next time --, the permission's own name after it, as Android says it.
// Continue opens the system's question (the caller's onContinued), Not now
// -- or Back -- leaves the Wi-Fi public (the caller's onRejected). As
// BatteryExemptionDialog: Continue has the focus and is the filled one, the
// question is the body's first line, not the title. A ConfirmDialog; the
// caller centers it.
ConfirmDialog
{
  id: wifi_name_dialog

  signal continued()

  //: The button that leaves the Wi-Fi unrecognised: BeeBEEP does not ask Android for the location.
  cancelText: qsTr( "Not now" )
  cancelAccessibleName: qsTr( "Not now: this Wi-Fi stays public" )
  actions: ConfirmAction
  {
    //: The button that goes on to Android's own question for the precise location.
    text: qsTr( "Continue" )
    accessibleName: qsTr( "Continue to Android's location question" )
    onTriggered: wifi_name_dialog.continued()
  }

  ColumnLayout
  {
    width: wifi_name_dialog.availableWidth
    spacing: 8

    Label
    {
      objectName: "wifiNameQuestion"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeBody
      font.bold: true
      Accessible.role: Accessible.Heading
      //: The title of the sentence before Android's location question: BeeBEEP wants to know this Wi-Fi again next time.
      text: qsTr( "Recognize this Wi-Fi" )
    }

    PlainLabel
    {
      objectName: "wifiNameSentence"
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: wifiNameAccess.askText()
    }
  }
}
