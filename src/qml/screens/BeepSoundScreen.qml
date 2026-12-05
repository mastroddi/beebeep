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
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"

// Which sound a new message plays -- pushed from SettingsNotificationsScreen.qml
// (Notifications/BeepSound): BeeBEEP's beep, 5.x's quieter one, a WAV of
// one's own (copied into the data folder; another choice deletes the copy)
// or, where the notifications can carry it, the system's own sound. A
// computer only. Applies instantly on tap; Play lets the person hear it.
Item
{
  id: beep_sound_screen

  // The sentence under the choices when a file could not be taken; empty otherwise.
  property string refusal: ""

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Sound of new messages" )
      onBackRequested: beep_sound_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, beep_sound_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        SettingsSection
        {
          Layout.fillWidth: true

          ChoiceRow
          {
            objectName: "beepSoundBeeBeep"
            title: qsTr( "BeeBEEP" )
            isDefault: true
            checked: notificationController.beepSound === "beebeep"
            onClicked:
            {
              beep_sound_screen.refusal = ""
              notificationController.beepSound = "beebeep"
            }
          }

          ChoiceRow
          {
            objectName: "beepSoundBeeBeep5"
            title: qsTr( "BeeBEEP 5.x" )
            description: qsTr( "The quieter beep of the earlier BeeBEEP." )
            checked: notificationController.beepSound === "beebeep5"
            onClicked:
            {
              beep_sound_screen.refusal = ""
              notificationController.beepSound = "beebeep5"
            }
          }

          ChoiceRow
          {
            objectName: "beepSoundOwn"
            title: qsTr( "A sound of your own…" )
            description: notificationController.beepSound === "own"
              ? qsTr( "Tap to choose another WAV file. Choosing another sound deletes BeeBEEP's copy." )
              : qsTr( "A WAV file of up to 10 seconds. BeeBEEP keeps a copy of it." )
            checked: notificationController.beepSound === "own"
            onClicked: own_file_dialog.open()
          }

          ChoiceRow
          {
            objectName: "beepSoundSystem"
            visible: notificationController.systemSoundAvailable || notificationController.beepSound === "system"
            showDivider: false
            title: qsTr( "The system's sound" )
            //: 'Do not disturb' is the system's own mode (Windows Focus, macOS Focus): use the system's word.
            description: qsTr( "Heard only with a notification shown, and follows the system's do not disturb." )
            checked: notificationController.beepSound === "system"
            onClicked:
            {
              beep_sound_screen.refusal = ""
              notificationController.beepSound = "system"
            }
          }
        }

        PlainLabel
        {
          objectName: "beepSoundRefusal"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: beep_sound_screen.refusal.length > 0
          wrapMode: Text.WordWrap
          color: theme.dangerColor
          text: beep_sound_screen.refusal
          Accessible.role: Accessible.AlertMessage
          Accessible.name: text
        }

        // The system's sound has nothing to play here: it comes with a notification.
        ActionButton
        {
          objectName: "beepSoundPlay"
          visible: notificationController.beepSound !== "system"
          Layout.alignment: Qt.AlignLeft
          iconName: "play"
          //: A button: hear the chosen sound now.
          text: qsTr( "Play" )
          Accessible.name: qsTr( "Listen to the sound of new messages" )
          onClicked: notificationController.previewBeep()
        }
      }
    }
  }

  FileDialog
  {
    id: own_file_dialog
    title: qsTr( "Choose a sound" )
    nameFilters: [ qsTr( "Sounds (*.wav)" ) ]
    onAccepted:
    {
      beep_sound_screen.refusal = notificationController.chooseOwnBeepFile( selectedFile )
        ? ""
        : qsTr( "BeeBEEP cannot use this file as a sound: choose a WAV file of up to 10 seconds." )
    }
  }

  Connections
  {
    target: notificationController
    function onOwnBeepFileRefused()
    {
      beep_sound_screen.refusal = qsTr( "BeeBEEP could not keep a copy of this file. Check the free space and try again." )
    }
  }
}
