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

// The microphone or the speaker BeeBEEP uses, pushed from
// SettingsAudioScreen.qml's rows: "System default" first, then each
// connected device by the name the system gives it, picked the moment a
// row is tapped (audioDevices keeps it). A chosen
// device that is not connected stays listed, checked, by the name it had:
// the system's default stands in until it is plugged in again.
//
// The Microphone page shows how loud the chosen microphone hears the
// person, live (Telegram Desktop's "Test microphone", WhatsApp Desktop's
// meter): microphoneLevelMeter listens only while this page is the one in
// front of a window that is shown. The Speaker page plays the ring once
// on the chosen speaker.
Item
{
  id: audio_device_screen
  objectName: "audioDeviceScreen"

  /** true: the microphone's page; false: the speaker's. */
  property bool input: true

  readonly property var devices: input ? audioDevices.microphones : audioDevices.speakers
  readonly property string chosen: input ? audioDevices.microphone : audioDevices.speaker
  readonly property string chosenName: input ? audioDevices.microphoneName : audioDevices.speakerName
  readonly property bool chosenConnected: input ? audioDevices.microphoneConnected : audioDevices.speakerConnected
  /** In front of a window that is shown: only then does the Microphone page listen. */
  readonly property bool inFront: visible && StackView.status === StackView.Active && Window.window !== null
                                  && Window.window.visible && Window.window.visibility !== Window.Minimized

  function choose( value )
  {
    if( audio_device_screen.input )
      audioDevices.chooseMicrophone( value )
    else
      audioDevices.chooseSpeaker( value )
  }

  Binding
  {
    target: microphoneLevelMeter
    property: "active"
    value: audio_device_screen.input && audio_device_screen.inFront
    restoreMode: Binding.RestoreValue
  }

  Component.onDestruction: if( audio_device_screen.input ) microphoneLevelMeter.active = false

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: audio_device_screen.input ? qsTr( "Microphone" ) : qsTr( "Speaker" )
      onBackRequested: audio_device_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, audio_device_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        // The microphone's level: a bar that grows with the voice, its length the meaning, never its colour.
        ColumnLayout
        {
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          spacing: 8
          visible: audio_device_screen.input

          PlainLabel
          {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.textSecondaryColor
            text: microphoneLevelMeter.denied ? microphoneAccess.deniedText() : qsTr( "Speak to see the level" )
          }

          Rectangle
          {
            id: level_track
            objectName: "microphoneLevelBar"
            Layout.fillWidth: true
            implicitHeight: 8
            radius: height / 2
            color: theme.dividerColor
            visible: !microphoneLevelMeter.denied
            Accessible.role: Accessible.ProgressBar
            //: Read by a screen reader on the microphone's level bar; %1 is a whole number from 0 to 100, in steps of 10.
            Accessible.name: qsTr( "Microphone level, %1 percent" ).arg( Math.round( microphoneLevelMeter.level * 10 ) * 10 )

            Rectangle
            {
              anchors.left: parent.left
              anchors.top: parent.top
              anchors.bottom: parent.bottom
              width: parent.width * microphoneLevelMeter.level
              radius: parent.radius
              color: theme.accentColor
            }
          }

          ActionButton
          {
            objectName: "microphoneSettingsButton"
            visible: microphoneLevelMeter.denied && microphoneAccess.canOpenSettings()
            text: microphoneAccess.settingsActionText()
            onClicked: microphoneAccess.openSettings()
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            objectName: "systemDefaultDevice"
            title: qsTr( "System default" )
            description: qsTr( "Whichever the system uses, and switches along with it" )
            checked: audio_device_screen.chosen === ""
            onClicked: audio_device_screen.choose( "" )
          }

          // The chosen device, unplugged: still the choice, by the name it had.
          ChoiceRow
          {
            objectName: "notConnectedDevice"
            visible: audio_device_screen.chosen !== "" && !audio_device_screen.chosenConnected
            //: A microphone or speaker chosen before and unplugged now; %1 is its name, as the system gave it.
            title: qsTr( "%1 (not connected)" ).arg( audio_device_screen.chosenName )
            checked: true
            onClicked: {} // already the choice: plugged in again, it is taken again
          }

          Repeater
          {
            model: audio_device_screen.devices

            delegate: ChoiceRow
            {
              required property var modelData
              title: modelData.name
              checked: audio_device_screen.chosen === modelData.value
              onClicked: audio_device_screen.choose( modelData.value )
            }
          }
        }

        ActionButton
        {
          objectName: "playTestSoundButton"
          Layout.alignment: Qt.AlignHCenter
          visible: !audio_device_screen.input
          iconName: "volume"
          text: qsTr( "Play a test sound" )
          onClicked: audioDevices.playTestSound()
        }
      }
    }
  }
}
