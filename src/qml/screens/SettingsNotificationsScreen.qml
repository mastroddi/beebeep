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

  // macOS keeps its own switches for BeeBEEP (banners, sounds, the Dock's count): always one click away.
  /** Set by a test only: a Mac's own words. */
  property bool onMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"

  SettingsSection
  {
    objectName: "notificationPermissionSection"
    Layout.fillWidth: true
    visible: notificationPermission.refused

    SettingsRow
    {
      objectName: "notificationPermissionRow"
      iconName: "bell-off"
      title: notifications_page.onMac ? qsTr( "macOS does not let BeeBEEP show notifications" )
                                      : qsTr( "Android does not let BeeBEEP show notifications" )
      subtitle: notifications_page.onMac ? qsTr( "New messages show only in the chat list, and the Dock shows no unread count." )
                                         : qsTr( "New messages show only in the chat list, and BeeBEEP running in the background only in Android's list of active apps." )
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
    objectName: "macNotificationSettingsSection"
    Layout.fillWidth: true
    visible: notifications_page.onMac && notificationPermission.available && !notificationPermission.refused

    SettingsRow
    {
      objectName: "macNotificationSettingsRow"
      iconName: "bell"
      title: qsTr( "Notifications and badges in macOS settings" )
      subtitle: qsTr( "Banners, sounds and the unread count on the Dock are chosen there." )
    }

    Item
    {
      Layout.fillWidth: true
      implicitHeight: mac_notification_settings_button.implicitHeight + 24

      ActionButton
      {
        id: mac_notification_settings_button
        objectName: "macNotificationSettingsButton"
        anchors.centerIn: parent
        kind: "outlined"
        iconName: "settings"
        text: qsTr( "Open macOS settings" )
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
        : qsTr( "A sound with each notification, unless your system's do not disturb is on." )
      trailing: ToggleSwitch
      {
        objectName: "notificationSoundSwitch"
        Accessible.name: qsTr( "Play a sound" ) // the row's title: the switch has no text of its own
        checked: notificationController.notificationSoundEnabled
        onToggled: notificationController.notificationSoundEnabled = checked
      }
    }

    // Which sound: a computer only (a phone's notification sounds as the system's settings say).
    SettingsRow
    {
      objectName: "beepSoundRow"
      visible: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
      enabled: notificationController.notificationsEnabled && notificationController.notificationSoundEnabled
      iconName: "play"
      title: qsTr( "Sound of new messages" )
      value: notificationController.beepSound === "beebeep5" ? qsTr( "BeeBEEP 5.x" )
        : notificationController.beepSound === "own" ? qsTr( "Your own" )
        : notificationController.beepSound === "system" ? qsTr( "The system's" )
        : qsTr( "BeeBEEP" )
      navigates: true
      onClicked: notifications_page.StackView.view.push( Qt.resolvedUrl( "BeepSoundScreen.qml" ) )
    }

    SettingsRow
    {
      id: window_alert_row
      objectName: "windowAlertRow"
      visible: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
      enabled: notificationController.notificationsEnabled
      iconName: "monitor"
      // A Mac has no taskbar: there the Dock's icon bounces.
      title: notifications_page.onMac ? qsTr( "Bounce the Dock icon" ) : qsTr( "Flash the window" )
      subtitle: notifications_page.onMac ? qsTr( "With each notification, BeeBEEP's icon in the Dock bounces while BeeBEEP is not in front, until you open it." )
                                         : qsTr( "With each notification, the taskbar button flashes while BeeBEEP is not in front, until you open it." )
      trailing: ToggleSwitch
      {
        objectName: "windowAlertSwitch"
        Accessible.name: window_alert_row.title // the row's title: the switch has no text of its own
        checked: notificationController.windowAlertEnabled
        onToggled: notificationController.windowAlertEnabled = checked
      }
    }

    SettingsRow
    {
      objectName: "windowShowRow"
      visible: notificationController.windowShowSupported
      enabled: notificationController.notificationsEnabled
      iconName: "monitor"
      title: qsTr( "Bring BeeBEEP to the front" )
      subtitle: qsTr( "A new message brings BeeBEEP in sight, over the other windows. You keep typing where you are." )
      trailing: ToggleSwitch
      {
        objectName: "windowShowSwitch"
        Accessible.name: qsTr( "Bring BeeBEEP to the front" ) // the row's title: the switch has no text of its own
        checked: notificationController.windowShownOnMessage
        onToggled: notificationController.windowShownOnMessage = checked
      }
    }

    SettingsRow
    {
      objectName: "newMessagesBarRow"
      visible: newMessagesBar.supported
      enabled: notificationController.notificationsEnabled
      iconName: "chat"
      //: A switch: a small bar, always in sight by the taskbar's clock, that says how many new messages wait.
      title: qsTr( "Show a bar for new messages" )
      subtitle: qsTr( "A small bar near the clock says how many new messages wait, over the other windows, until you read them. With \"Bring BeeBEEP to the front\" on, the window comes instead." )
      trailing: ToggleSwitch
      {
        objectName: "newMessagesBarSwitch"
        Accessible.name: qsTr( "Show a bar for new messages" ) // the row's title: the switch has no text of its own
        checked: newMessagesBar.enabled
        onToggled: newMessagesBar.enabled = checked
      }
    }
  }
}
