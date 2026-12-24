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
import QtQuick.Layouts
import "../components"

// "How BeeBEEP searches", opened by the "Add users" page's last row: how
// far a search looks and by which ways. Every choice is the person's last
// one, kept (firstContactController.searchDistance, appController.searchBy*),
// and is what each search uses: "Refresh users", the empty list's "Search
// again", the next start. Nothing here starts one.
SettingsPage
{
  id: search_ways_screen
  objectName: "searchWaysScreen"

  title: qsTr( "How %1 searches" ).arg( Qt.application.name )

  // With the Network switch off there is no network search to set, and the distance is greyed.
  SettingsSection
  {
    objectName: "searchDistanceSection"
    Layout.fillWidth: true
    visible: firstContactController.searchDistanceMatters
    title: qsTr( "How far to search" )

    Item
    {
      Layout.fillWidth: true
      implicitHeight: search_distance_control.implicitHeight + 24

      SearchDistanceControl
      {
        id: search_distance_control
        objectName: "searchDistanceControl"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        enabled: appController.searchByNetwork
        opacity: enabled ? 1 : 0.5
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true
    title: qsTr( "Discovery" )

    SettingsRow
    {
      iconName: "wifi"
      title: qsTr( "Network" )
      subtitle: qsTr( "Look for users on this Wi-Fi or cable." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Network" ) // the row's title: the switch has no text of its own
        checked: appController.searchByNetwork
        onToggled: appController.searchByNetwork = checked
      }
    }

    // The row and its note, one entry of the card: the divider comes after both.
    ColumnLayout
    {
      id: bluetooth_search_group
      objectName: "bluetoothSearchGroup"
      // Both managed by SettingsSection, as a row's.
      property bool showDivider: true
      property bool dividerHooked: false
      Layout.fillWidth: true
      spacing: 0

      // Refused at the last search: where the system allows it, in place
      // of the explanation; off the air for another cause: why, and what
      // to do -- a warning when the network password's keys are missing,
      // since then there is no Bluetooth at all.
      SettingsRow
      {
        id: bluetooth_search_row
        objectName: "bluetoothSearchRow"
        Layout.fillWidth: true
        showDivider: false // the group's own, under its note
        readonly property bool warns: appController.bluetoothRefusal.length === 0 && appController.bluetoothSearchProblemIsWarning
        iconName: warns ? "alert" : "bluetooth"
        title: qsTr( "Bluetooth" )
        //: Beside the "Bluetooth" switch of a search on a computer, where Bluetooth is off until turned on and not final yet.
        tag: appController.bluetoothExperimental && !unavailable ? qsTr( "Experimental" ) : ""
        lockedByAdministrator: appController.bluetoothTurnedOffByAdministrator
        unavailableBecause: appController.bluetoothSearchTurnedOffNote
        subtitle: unavailable ? unavailableBecause
                : appController.bluetoothRefusal.length > 0 ? appController.bluetoothRefusal
                : appController.bluetoothSearchProblem.length > 0 ? appController.bluetoothSearchProblem
                : qsTr( "Find nearby devices directly, without a shared Wi-Fi network." )
        subtitleColor: warns ? theme.dangerColor : theme.textSecondaryColor
        trailing: ToggleSwitch
        {
          Accessible.name: qsTr( "Bluetooth" ) // the row's title: the switch has no text of its own
          Accessible.description: bluetooth_search_row.tag // its tag, "Experimental" on a computer
          checked: appController.searchByBluetooth
          onToggled: appController.searchByBluetooth = checked
        }
      }

      // Only for a Bluetooth that works: refused or off the air, the row above says what to do first.
      BluetoothFoundNote
      {
        Layout.fillWidth: true
        Layout.leftMargin: 58 // under the row's words
        Layout.rightMargin: 14
        Layout.bottomMargin: 12
        font.pointSize: theme.fontSizeCaption // as the row's own line
        visible: !appController.bluetoothAlwaysOn && appController.searchByBluetooth
                 && appController.bluetoothRefusal.length === 0 && appController.bluetoothSearchProblem.length === 0
      }

      Rectangle
      {
        visible: bluetooth_search_group.showDivider
        Layout.fillWidth: true
        Layout.leftMargin: 58
        implicitHeight: 1
        color: theme.dividerColor
      }
    }

    SettingsRow
    {
      iconName: "transfer"
      title: qsTr( "Multicast" )
      subtitle: qsTr( "Also look across the office's other networks. Some networks block it." )
      objectName: "multicastSearchRow"
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Multicast" ) // the row's title: the switch has no text of its own
        checked: appController.searchByMulticast
        onToggled: appController.searchByMulticast = checked
      }
    }
  }
}
