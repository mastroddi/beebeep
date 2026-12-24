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

// Settings > General, the first section: how BeeBEEP runs on this device,
// its rows by platform. On a computer: starting at login, closing to the
// system tray (minimized where the desktop has none), BeeBEEP's own keyboard
// shortcuts, and Quit. **Quit here** because Windows and Linux have no menu
// bar: on a desktop with no tray, closing the window only minimizes it, and
// this row is the mouse's way out -- appActions.quit, a real quit, never the
// close path. On Android, the phone's counterpart of those: running in the
// background, the switch first, on by default, its cost said under it --
// off, the phone may pause BeeBEEP once it is not in front. While it is on,
// the battery: whether Android holds BeeBEEP back to save it (the state in
// words and an icon, with the one way out of each: the system's question
// while optimized, its settings while restricted), and the phones that put
// apps to sleep, said for every maker alike -- their paths differ and change
// with each update. Then what the person should know: after a restart of the
// phone BeeBEEP runs again once opened, and swiping it away from the recent
// apps quits it, as the notification's Quit does. iOS has none of these, and
// the list does not show the section there.
//
// **The computer's rows in a Loader**: systemTrayController and windowHider
// are context properties on a desktop only (Main.cpp), so on a phone those
// rows are never made.
SettingsPage
{
  id: general_page
  objectName: "settingsGeneral"
  title: qsTr( "General" )

  readonly property bool isDesktop: Qt.platform.os !== "android" && Qt.platform.os !== "ios"
  /** Set by a test only: a Mac's own words. */
  property bool onMac: Qt.platform.os === "osx" || Qt.platform.os === "macos"

  Loader
  {
    objectName: "settingsGeneralDesktopLoader"
    Layout.fillWidth: true
    active: general_page.isDesktop
    visible: active

    sourceComponent: ColumnLayout
    {
      spacing: 18

      SettingsSection
      {
        Layout.fillWidth: true

        // What the system says now: off in its own settings is off here.
        StartAtLoginRow
        {
          objectName: "startAtLoginRow"
          visible: startAtLogin.available
          switchOn: startAtLogin.on
          switchEnabled: !startAtLogin.heldOffBySystem
          onSwitched: function( on ) { startAtLogin.setOn( on ) }
        }

        // macOS: an application may not undo what the person turned off in System Settings, so the way back is said and opened.
        SettingsRow
        {
          objectName: "startAtLoginHeldOffRow"
          visible: startAtLogin.available && startAtLogin.heldOffBySystem
          iconName: "settings"
          title: qsTr( "Turned off in System Settings. BeeBEEP cannot turn it back on from here." )
          trailing: ActionButton
          {
            objectName: "startAtLoginOpenSettingsButton"
            text: qsTr( "Open settings" )
            Accessible.name: text
            onClicked: startAtLogin.openSystemSettings()
          }
        }

        // How the window comes up at every start: its own page, three choices; an administrator's rc may set it.
        SettingsRow
        {
          objectName: "startWindowRow"
          iconName: "monitor"
          lockedByAdministrator: startWindowSetting.locked
          title: qsTranslate( "StartWindowScreen", "At start" )
          value: startWindowSetting.start === "minimized" ? qsTranslate( "CloseActionScreen", "Minimize it" )
               : startWindowSetting.start === "tray" ? ( general_page.onMac ? qsTranslate( "StartWindowScreen", "Keep it closed" ) : qsTranslate( "CloseActionScreen", "Hide it in the tray" ) )
               : qsTranslate( "StartWindowScreen", "Open the window" )
          navigates: true
          onClicked: general_page.StackView.view.push( Qt.resolvedUrl( "StartWindowScreen.qml" ) )
        }

        // What the window's close button does: its own page, three choices.
        SettingsRow
        {
          objectName: "closeActionRow"
          // No choice on a Mac: the window closes and BeeBEEP stays in the Dock, as every Mac application.
          visible: !general_page.onMac
          iconName: "monitor"
          title: qsTr( "When the window is closed" )
          value: closeActionSetting.action === "Minimize" ? qsTr( "Minimize it" )
               : closeActionSetting.action === "Quit" ? qsTr( "Quit BeeBEEP" )
               : qsTr( "Hide it in the tray" )
          navigates: true
          onClicked: general_page.StackView.view.push( Qt.resolvedUrl( "CloseActionScreen.qml" ) )
        }

        // A chat out of the main window: its own page. A phone and a tablet have none. The administrator's mark only
        // when the windows are locked off: locked on, the page keeps the person's own "Remember" switch.
        SettingsRow
        {
          objectName: "chatWindowsRow"
          visible: chatWindowsSetting !== null
          lockedByAdministrator: chatWindowsSetting !== null && chatWindowsSetting.enabledLocked && !chatWindowsSetting.enabled
          iconName: "window-detach"
          title: qsTranslate( "ChatWindowsScreen", "Chats in their own window" )
          value: chatWindowsSetting !== null && chatWindowsSetting.enabled ? qsTr( "On" ) : qsTr( "Off" )
          navigates: true
          onClicked: general_page.StackView.view.push( Qt.resolvedUrl( "ChatWindowsScreen.qml" ) )
        }

        // An action, done at once: for a window lost off the screen, or left in a shape nobody wants.
        SettingsRow
        {
          objectName: "resetWindowsRow"
          iconName: "app-window"
          //: A fresh start for the window's layout, as Visual Studio's "Reset Window Layout": never "restore" in the sense of bringing back an earlier arrangement.
          title: qsTr( "Reset BeeBEEP's window" )
          subtitle: chatWindowsSetting !== null && chatWindowsSetting.enabled
            ? qsTr( "Back to its original size and position, and attaches the chats again" )
            : qsTr( "Back to its original size and position" )
          navigates: true // a button for the keyboard and the assistive tools
          showsChevron: false
          onClicked: windowGeometryController.resetWindows()
        }

        // BeeBEEP's own keys: off until turned on there.
        SettingsRow
        {
          iconName: "settings"
          title: qsTr( "Keyboard shortcuts" )
          value: shortcutSettings.enabled
            ? qsTr( "On" )
            //: The state of the keyboard shortcuts: the subject is plural.
            : qsTr( "Off" )
          navigates: true
          onClicked: general_page.StackView.view.push( Qt.resolvedUrl( "ShortcutsScreen.qml" ) )
        }
      }

      SettingsSection
      {
        Layout.fillWidth: true

        SettingsRow
        {
          objectName: "quitRow"
          navigates: true // an action: a button for the keyboard and the assistive tools
          showsChevron: false // it opens no page of ours
          iconName: appActions.quit.iconName
          title: appActions.quit.text
          value: appActions.quit.shortcutText
          enabled: appActions.quit.enabled
          showDivider: false
          onClicked: appActions.quit.trigger()
        }
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true
    visible: runInBackground.available

    SettingsRow
    {
      objectName: "runInBackgroundRow"
      iconName: "battery"
      title: qsTr( "Run in the background" )
      subtitle: runInBackground.enabled
        ? qsTr( "Get messages even with the screen locked and other apps open. BeeBEEP shows it in a notification, and uses a little more battery." )
        : qsTr( "Turn it on to get messages even with the screen locked: otherwise the phone may pause BeeBEEP, and messages wait until you open it." )
      trailing: ToggleSwitch
      {
        objectName: "runInBackgroundSwitch"
        Accessible.name: qsTr( "Run in the background" ) // the row's title: the switch has no text of its own
        checked: runInBackground.enabled
        onToggled: runInBackground.enabled = checked
      }
    }
  }

  SettingsSection
  {
    objectName: "runInBackgroundBatterySection"
    Layout.fillWidth: true
    visible: runInBackground.available && runInBackground.enabled && batteryExemption.available

    SettingsRow
    {
      objectName: "batteryUseRow"
      iconName: batteryExemption.restricted ? "alert" : batteryExemption.exempt ? "check" : "battery"
      title: qsTr( "Battery use" )
      subtitle: batteryExemption.restricted
        //: The operating system's own words: use what that system shows in this language.
        ? qsTr( "Restricted: messages wait until you open BeeBEEP. To get them with the screen locked, set its battery use to Unrestricted in Android's settings for BeeBEEP." )
        : batteryExemption.exempt
          //: The operating system's own words: use what that system shows in this language.
          ? qsTr( "Unrestricted: messages arrive even with the screen locked." )
          //: Names the button 'Allow': use exactly that button's translation.
          //: The operating system's own words: use what that system shows in this language.
          : qsTr( "Optimized: while the phone sleeps, messages may arrive late. Allow gets them at once." )
    }

    Item
    {
      Layout.fillWidth: true
      visible: !batteryExemption.exempt
      implicitHeight: battery_use_button.implicitHeight + 24

      ActionButton
      {
        id: battery_use_button
        objectName: "batteryUseButton"
        anchors.centerIn: parent
        kind: "filled"
        iconName: batteryExemption.restricted ? "settings" : "check"
        text: batteryExemption.restricted ? qsTr( "Open settings" ) : qsTr( "Allow" )
        onClicked: batteryExemption.restricted ? batteryExemption.openSettings() : batteryExemption.request()
      }
    }

    SettingsRow
    {
      objectName: "appsPutToSleepRow"
      iconName: "pause"
      title: qsTr( "Apps put to sleep" )
      subtitle: qsTr( "Some phones put apps to sleep when you do not open them for a few days. In your phone's battery settings, let BeeBEEP stay active." )
    }

    Item
    {
      Layout.fillWidth: true
      implicitHeight: app_info_button.implicitHeight + 24

      ActionButton
      {
        id: app_info_button
        objectName: "appInfoButton"
        anchors.centerIn: parent
        iconName: "info"
        text: qsTr( "Open app info" )
        onClicked: batteryExemption.openSettings()
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true
    visible: runInBackground.available
    title: qsTr( "Good to know" )

    SettingsRow
    {
      objectName: "runInBackgroundRestartRow"
      iconName: "clock"
      title: qsTr( "After a restart of the phone" )
      subtitle: qsTr( "BeeBEEP runs again once you open it." )
    }

    SettingsRow
    {
      objectName: "runInBackgroundQuitRow"
      iconName: "close"
      title: qsTr( "Closing BeeBEEP" )
      //: Names the button 'Quit': use exactly that button's translation.
      subtitle: qsTr( "Swiping BeeBEEP away from the recent apps quits it, as Quit in its notification does." )
    }
  }
}
