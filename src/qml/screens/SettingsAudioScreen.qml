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

// Settings > Audio, where the person chooses devices (a computer; on a
// phone the system routes the voice, and the list does not show the section
// there): the microphone and the speaker of the calls, the voice notes and
// the ring -- one choice for all, as Telegram Desktop's Call settings and
// WhatsApp Desktop's Video & voice. The camera joins them when video comes,
// and the section is then "Audio and video".
SettingsPage
{
  id: audio_page
  objectName: "settingsAudio"
  title: qsTr( "Audio" )

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      objectName: "microphoneRow"
      iconName: "mic"
      title: qsTr( "Microphone" )
      value: audioDevices.microphone === "" ? qsTr( "System default" ) : audioDevices.microphoneName
      navigates: true
      onClicked: audio_page.StackView.view.push( Qt.resolvedUrl( "AudioDeviceScreen.qml" ), { input: true } )
    }

    SettingsRow
    {
      objectName: "speakerRow"
      iconName: "volume"
      title: qsTr( "Speaker" )
      value: audioDevices.speaker === "" ? qsTr( "System default" ) : audioDevices.speakerName
      navigates: true
      onClicked: audio_page.StackView.view.push( Qt.resolvedUrl( "AudioDeviceScreen.qml" ), { input: false } )
    }
  }
}
