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

// Settings > Notifications: the global switch, on by default; each chat
// also has its own mute (the bell in its header). Either holds only the
// OS notification, never the unread counts. Under it the beep, BeeBEEP's
// own sound with a notification: no notification, no beep, so it is
// disabled while notifications are off. The window's flash follows the
// same rule, and shows on a desktop only: a phone has no taskbar.
// Above them all, when Android does not let BeeBEEP show notifications --
// its question refused, or the switch turned off in its settings --, a
// line says so with the way out: Android's own settings, since BeeBEEP
// never asks twice.
SettingsPage
{
  id: notifications_page
  objectName: "settingsNotifications"
  title: qsTr( "Notifications" )

  SettingsSection
  {
    objectName: "notificationPermissionSection"
    Layout.fillWidth: true
    visible: notificationPermission.refused

    SettingsRow
    {
      objectName: "notificationPermissionRow"
      iconName: "bell-off"
      title: qsTr( "Android does not let BeeBEEP show notifications" )
      subtitle: qsTr( "New messages show only in the chat list, and BeeBEEP running in the background only in Android's list of active apps." )
    }

    Item
    {
      Layout.fillWidth: true
      implicitHeight: notification_settings_button.implicitHeight + 24

      ActionButton
      {
        id: notification_settings_button
        objectName: "notificationPermissionButton"
        anchors.centerIn: parent
        kind: "filled"
        iconName: "settings"
        text: qsTr( "Open settings" )
        onClicked: notificationPermission.openSettings()
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      iconName: "bell"
      title: qsTr( "Show notifications" )
      subtitle: qsTr( "When off, new messages only show up in the chat list with their unread count. A single chat can be muted from the bell at its top." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Show notifications" ) // the row's title: the switch has no text of its own
        checked: notificationController.notificationsEnabled
        onToggled: notificationController.notificationsEnabled = checked
      }
    }

    SettingsRow
    {
      objectName: "notificationSoundRow"
      enabled: notificationController.notificationsEnabled
      iconName: "volume"
      title: qsTr( "Play a sound" )
      // On Android the notification sounds by itself, as its kind is set in Android's settings: this switch silences it.
      subtitle: Qt.platform.os === "android"
        //: 'Do not disturb' is the system's own mode (Android Do Not Disturb, iOS Focus): use the system's word.
        ? qsTr( "Each notification sounds as Android's settings set it for its kind, unless do not disturb is on." )
        //: 'Do not disturb' is the system's own mode (Android Do Not Disturb, iOS Focus): use the system's word.
        : qsTr( "BeeBEEP's own beep with each notification, unless your system's do not disturb is on." )
      trailing: ToggleSwitch
      {
        objectName: "notificationSoundSwitch"
        Accessible.name: qsTr( "Play a sound" ) // the row's title: the switch has no text of its own
        checked: notificationController.notificationSoundEnabled
        onToggled: notificationController.notificationSoundEnabled = checked
      }
    }

    SettingsRow
    {
      objectName: "windowAlertRow"
      visible: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
      enabled: notificationController.notificationsEnabled
      iconName: "monitor"
      title: qsTr( "Flash the window" )
      subtitle: qsTr( "With each notification, the taskbar button flashes while BeeBEEP is not in front, until you open it." )
      trailing: ToggleSwitch
      {
        objectName: "windowAlertSwitch"
        Accessible.name: qsTr( "Flash the window" ) // the row's title: the switch has no text of its own
        checked: notificationController.windowAlertEnabled
        onToggled: notificationController.windowAlertEnabled = checked
      }
    }
  }
}
