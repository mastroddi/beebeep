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
import BeeBEEP

// The sample plugin's session screen: what BeeBEEP loads from
// PluginManifest::sessionScreenUrl into its generic session screen, handing
// it `session` -- the plugin's own SamplePluginSession, a QObject -- and
// `sessionId`. A plugin's screen is a plain Item that binds to its own
// object and nothing else: BeeBEEP's header, its End button and its
// navigation are outside, around it. Its Send is BeeBEEP's own ActionButton
// (`import BeeBEEP`), as a first-party plugin's screen may use; a third
// party's keeps to Qt Quick and the `theme`.
Item
{
  id: sample_session_screen

  property var session: null
  property var sessionId: ""

  ColumnLayout
  {
    anchors.fill: parent
    anchors.margins: 12
    spacing: 8

    PlainLabel
    {
      Layout.fillWidth: true
      wrapMode: Text.WordWrap
      text: sample_session_screen.session ? qsTr( "With %1" ).arg( sample_session_screen.session.participantNames.join( ", " ) ) : ""
    }

    ListView
    {
      id: log_view
      objectName: "sampleLog"
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      model: sample_session_screen.session ? sample_session_screen.session.log : []
      delegate: PlainLabel
      {
        width: ListView.view.width
        wrapMode: Text.WordWrap
        text: modelData
      }
      onCountChanged: positionViewAtEnd()
    }

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 8

      TextField
      {
        id: line_field
        objectName: "sampleLine"
        inputMethodHints: Qt.ImhNoFullscreen
        Layout.fillWidth: true
        placeholderText: qsTr( "Type something to echo" )
        onAccepted: send_button.clicked()
      }

      ActionButton
      {
        id: send_button
        objectName: "sampleSend"
        kind: "filled"
        iconName: "send"
        mirrorInRtl: true
        text: qsTr( "Send" )
        enabled: ( line_field.text + line_field.preeditText ).trim().length > 0 && sample_session_screen.session !== null
        onClicked:
        {
          sample_session_screen.session.invoke( "send", [ line_field.text ] )
          line_field.clear()
        }
      }
    }
  }
}
