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

// BeeBEEP's own question before Android's, to let it run in the
// background, out of the battery optimization: shown once, while
// batteryExemption.askPending. **Asked on what it gives, not on what it
// costs**: the notifications with the screen locked are the question, the
// battery a note under it. Allow opens the system's question
// (batteryExemption.request()), Not now -- or Back -- rejects it and asks
// nothing more (the caller's onRejected); Settings > General, Battery use,
// keeps the way back. **Allow has the focus** and is the filled one: the
// person reads why, then says yes to the system. **The question is the
// body's first line, not the title**: every style's title strip elides to
// one line, and the question does not fit one on a phone; the strip stays
// empty. A ConfirmDialog; the caller centers it.
ConfirmDialog
{
  id: battery_exemption_dialog

  //: The button that leaves the battery question for later.
  cancelText: qsTr( "Not now" )
  cancelAccessibleName: qsTr( "Not now: keep the battery optimization" )
  actions: ConfirmAction
  {
    //: The button that opens Android's own question to run outside the battery optimization.
    text: qsTr( "Allow" )
    accessibleName: qsTr( "Allow notifications with the screen locked" )
    onTriggered: batteryExemption.request()
  }

  ColumnLayout
  {
    width: battery_exemption_dialog.availableWidth
    spacing: 8

    Label
    {
      id: question_label
      objectName: "batteryExemptionQuestion"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeBody
      font.bold: true
      Accessible.role: Accessible.Heading
      text: qsTr( "Do you want BeeBEEP to notify you even when the screen is locked?" )
    }

    Label
    {
      objectName: "batteryExemptionSentence"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: qsTr( "This uses a little more battery: you can turn it off at any time in Settings." )
    }

    Label
    {
      objectName: "batteryExemptionSystemNote"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeCaption
      color: theme.textSecondaryColor
      text: qsTr( "Android will ask you to confirm." )
    }
  }
}
