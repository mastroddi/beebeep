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
import "../components/PresenceText.js" as PresenceText

// Settings > Privacy: who sees the profile details, group
// invitations, the contacts not seen for a while, and BEEP over Bluetooth;
// the circles are Settings > Office's.
SettingsPage
{
  id: privacy_page
  objectName: "settingsPrivacy"
  title: qsTr( "Privacy" )

  /** "nearby": that card scrolled into view, as a swipe brings it -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "nearby" ) nearby_scroll_timer.start()

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: nearby_scroll_timer
    interval: 300
    onTriggered: privacy_page.scrollToCard( nearby_section )
  }

  // Everything this card holds turns on who is a contact: what they see,
  // and whose invitations arrive.
  SettingsSection
  {
    Layout.fillWidth: true
    title: qsTr( "Contacts" )

    SettingsRow
    {
      iconName: "user"
      title: qsTr( "Profile details" )
      value: appController.profileShareContactsOnly ? qsTr( "Contacts" ) : qsTr( "Everyone" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "ShareModeScreen.qml" ) )
    }

    // Who is told our Busy and In a call: contacts or nobody, never everyone.
    SettingsRow
    {
      objectName: "statusShareRow"
      iconName: "clock"
      title: qsTr( "Who sees my status" )
      value: appController.statusSharedWithContacts ? qsTr( "My contacts" ) : qsTr( "Nobody" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "StatusShareScreen.qml" ) )
    }

    // A computer left alone says Away by itself; a phone never does, so the row is not there.
    SettingsRow
    {
      objectName: "awayAfterRow"
      visible: appController.awayByItself
      iconName: "clock"
      title: qsTr( "Away when not in use" )
      value: PresenceText.awayAfter( appController.awayAfterMinutes )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "AwayAfterScreen.qml" ) )
    }

    // Whose phone or computer nearby can tell this device is theirs, with no connection.
    SettingsRow
    {
      objectName: "bluetoothRecognitionRow"
      iconName: "bluetooth"
      lockedByAdministrator: appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "Who can recognize me over Bluetooth" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      subtitle: unavailableBecause
      value: appController.bluetoothRecognisedBy === "Nobody" ? qsTr( "Nobody" )
             : appController.bluetoothRecognisedBy === "ContactsAndGroupMembers" ? qsTr( "Contacts and group members" )
             : appController.bluetoothRecognisedBy === "Everyone" ? qsTr( "Everyone" )
             : qsTr( "Contacts" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "BluetoothRecognitionScreen.qml" ) )
    }

    // Off by default -- such an invitation arrives with the bubble's
    // warning; on, it never shows.
    SettingsRow
    {
      iconName: "users"
      title: qsTr( "Group invitations only from contacts" )
      subtitle: qsTr( "Invitations from people who are not your contacts are discarded without being shown." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Group invitations only from contacts" ) // the row's title: the switch has no text of its own
        checked: appController.dropGroupInvitationsFromNonContacts
        onToggled: appController.updateDropGroupInvitationsFromNonContacts( checked )
      }
    }

    // Off by default -- on, any contact can put you into any group; you
    // leave it as any other. A game's invitation always asks.
    SettingsRow
    {
      iconName: "users"
      title: qsTr( "Accept group invitations from contacts" )
      subtitle: qsTr( "You join without being asked; you can leave any group at any time." )
      trailing: ToggleSwitch
      {
        Accessible.name: qsTr( "Accept group invitations from contacts" ) // the row's title: the switch has no text of its own
        checked: appController.acceptGroupInvitationsFromContacts
        onToggled: appController.updateAcceptGroupInvitationsFromContacts( checked )
      }
    }

    // The inactive-user cleanup: on with 30 active days by default. The
    // days are this device's days of use, never the calendar's; whoever
    // left messages is only hidden, so the messages keep their names.
    SettingsRow
    {
      id: inactive_row
      /** The days the title names: the current ones, or what turning the switch on again starts from. */
      readonly property int shownDays: appController.inactiveUserDays > 0 ? appController.inactiveUserDays : appController.defaultInactiveUserDays
      iconName: "clock"
      title: qsTr( "Remove contacts not seen for %n day(s)", "", inactive_row.shownDays )
      subtitle: qsTr( "Counted in the days BeeBEEP was used on this device. Their messages stay." )
      trailing: ToggleSwitch
      {
        objectName: "inactiveUsersSwitch"
        Accessible.name: inactive_row.title // the row's title: the switch has no text of its own
        checked: appController.inactiveUserDays > 0
        onToggled: appController.updateInactiveUserDays( checked ? appController.defaultInactiveUserDays : 0 )
      }
    }

    // The days, while the cleanup is on: digits only, 1 to the top --
    // a wrong value cannot be typed, and a field left empty keeps the
    // value it had.
    // A row of the card for its dividers (SettingsSection sets showDivider),
    // under the title's column.
    Item
    {
      id: inactive_days_row
      property bool dividerHooked: false
      property bool showDivider: true

      Layout.fillWidth: true
      visible: appController.inactiveUserDays > 0
      implicitHeight: 10 + inactive_days_layout.implicitHeight + 14

      RowLayout
      {
        id: inactive_days_layout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 10 // clear of the divider over it
        anchors.leftMargin: 14 + 32 + 12
        anchors.rightMargin: 14
        spacing: 8

        Label
        {
          textFormat: Text.PlainText
          // Before the field, wrapping in what the field leaves of the row.
          Layout.maximumWidth: Math.max( 0, inactive_days_layout.width - inactive_days_layout.spacing - inactive_days_field.width )
          text: qsTr( "Days of use:" )
          wrapMode: Text.Wrap
          color: theme.textSecondaryColor
          Accessible.ignored: true // the field's name says it
        }

        TextField
        {
          id: inactive_days_field
          objectName: "inactiveDaysField"
          Layout.preferredWidth: 110
          text: appController.inactiveUserDays
          inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoFullscreen
          validator: IntValidator { bottom: 1; top: appController.maxInactiveUserDays }
          Accessible.name: qsTr( "Days of use before removal" )
          Accessible.description: inactive_row.subtitle
          onEditingFinished:
          {
            if( acceptableInput )
              appController.updateInactiveUserDays( parseInt( text ) )
            else
              text = appController.inactiveUserDays // never a value it would not keep
          }
        }

        Item { Layout.fillWidth: true }
      }

      Rectangle
      {
        visible: inactive_days_row.showDivider
        height: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14 + 32 + 12
        color: theme.dividerColor
        Accessible.ignored: true
      }
    }

    // What each new group starts with (GroupRulesCard.qml): the group
    // then keeps its own number, changed in its details by its admins.
    SettingsRow
    {
      id: group_days_row
      readonly property int shownDays: appController.groupMemberDays > 0 ? appController.groupMemberDays : appController.defaultGroupMemberDays
      iconName: "group"
      title: qsTr( "Remove members of new groups not seen for %n day(s)", "", group_days_row.shownDays )
      subtitle: qsTr( "Each group keeps its own number; its admins change it in the group's details." )
      trailing: ToggleSwitch
      {
        objectName: "groupMemberDaysSwitch"
        Accessible.name: group_days_row.title // the row's title: the switch has no text of its own
        checked: appController.groupMemberDays > 0
        onToggled: appController.updateGroupMemberDays( checked ? appController.defaultGroupMemberDays : 0 )
      }
    }

    Item
    {
      id: group_days_field_row
      property bool dividerHooked: false
      property bool showDivider: true

      Layout.fillWidth: true
      visible: appController.groupMemberDays > 0
      implicitHeight: 10 + group_days_layout.implicitHeight + 14

      RowLayout
      {
        id: group_days_layout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 10 // clear of the divider over it
        anchors.leftMargin: 14 + 32 + 12
        anchors.rightMargin: 14
        spacing: 8

        Label
        {
          textFormat: Text.PlainText
          // Before the field, wrapping in what the field leaves of the row.
          Layout.maximumWidth: Math.max( 0, group_days_layout.width - group_days_layout.spacing - group_days_field.width )
          text: qsTr( "Days of use:" )
          wrapMode: Text.Wrap
          color: theme.textSecondaryColor
          Accessible.ignored: true // the field's name says it
        }

        TextField
        {
          id: group_days_field
          objectName: "groupMemberDaysField"
          Layout.preferredWidth: 110
          text: appController.groupMemberDays
          inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoFullscreen
          validator: IntValidator { bottom: 1; top: appController.maxInactiveUserDays }
          Accessible.name: qsTr( "Days of use before a member of a new group is removed" )
          Accessible.description: group_days_row.subtitle
          onEditingFinished:
          {
            if( acceptableInput )
              appController.updateGroupMemberDays( parseInt( text ) )
            else
              text = appController.groupMemberDays // never a value it would not keep
          }
        }

        Item { Layout.fillWidth: true }
      }

      Rectangle
      {
        visible: group_days_field_row.showDivider
        height: 1
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14 + 32 + 12
        color: theme.dividerColor
        Accessible.ignored: true
      }
    }
  }

  // BEEP over Bluetooth from whoever is not a contact: people nearby (on by
  // default), businesses' announcements (off by default: commercial
  // messages from strangers only when asked for), and the businesses
  // blocked. A contact's BEEP, and a call for help, are heard whatever these
  // say. Each switch also decides whether this device passes those on: the
  // captions say so. Set by the administrator's rc: the mark, not editable.
  SettingsSection
  {
    id: nearby_section
    objectName: "nearbySection"
    Layout.fillWidth: true
    //: A Privacy card: BEEP over Bluetooth from people and businesses that are not contacts.
    title: qsTr( "Nearby over Bluetooth" )

    // Where Bluetooth is turned off: why, once for the whole card, whose rows are all held back.
    SettingsRow
    {
      objectName: "nearbyTurnedOffNote"
      visible: title.length > 0
      title: appController.bluetoothTurnedOffNote
    }

    SettingsRow
    {
      id: hear_people_row
      objectName: "hearPeopleNearbyRow"
      iconName: "bluetooth"
      lockedByAdministrator: appController.hearPeopleNearbyLocked || appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "Hear people nearby over Bluetooth" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      subtitle: qsTr( "BEEPs from people who are not your contacts. Your device passes them on too. A contact's BEEP and a call for help always reach you." )
      trailing: ToggleSwitch
      {
        objectName: "hearPeopleNearbySwitch"
        Accessible.name: hear_people_row.title // the row's title: the switch has no text of its own
        checked: appController.hearsPeopleNearbyOverBluetooth && appController.bluetoothTurnedOffNote.length === 0
        onToggled: appController.updateHearsPeopleNearbyOverBluetooth( checked )
      }
    }

    SettingsRow
    {
      id: show_businesses_row
      objectName: "showBusinessesRow"
      iconName: "flag"
      lockedByAdministrator: appController.showBusinessesLocked || appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "Show announcements from businesses" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      subtitle: qsTr( "Offers and news from businesses nearby, shown in BEEP. Your device passes them on too." )
      trailing: ToggleSwitch
      {
        objectName: "showBusinessesSwitch"
        Accessible.name: show_businesses_row.title // the row's title: the switch has no text of its own
        checked: appController.showsBusinessesAnnouncements && appController.bluetoothTurnedOffNote.length === 0
        onToggled: appController.updateShowsBusinessesAnnouncements( checked )
      }
    }

    // One choice, never a number: Near, Normal or Far. Set by the rc's meshPublicBeepHopLimit: the mark, not editable.
    SettingsRow
    {
      objectName: "beepDistanceRow"
      iconName: "walkie-talkie"
      lockedByAdministrator: appController.beepDistanceLocked || appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "How far your BEEPs travel over Bluetooth" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      subtitle: qsTr( "A call for help always travels as far as it can." )
      value: appController.beepDistanceOverBluetooth === "Near" ? qsTr( "Near" )
             : appController.beepDistanceOverBluetooth === "Far" ? qsTr( "Far" )
             : appController.beepDistanceOverBluetooth === "Normal" ? qsTr( "Normal" )
             : qsTr( "Custom" ) // a number no choice gives: a --param, a measurement
      navigates: !appController.beepDistanceLocked
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "BeepDistanceScreen.qml" ) )
    }

    // How many earlier BEEPs, both ways: None, 5, 10 (the default) or 20. Set by the rc's meshSquareHistoryBeeps: the mark, not editable.
    SettingsRow
    {
      objectName: "earlierBeepsRow"
      iconName: "clock"
      lockedByAdministrator: appController.earlierBeepsLocked || appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "Earlier BEEPs over Bluetooth" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      subtitle: qsTr( "BEEPs you missed in the last quarter of an hour, handed over when you meet someone." )
      value: appController.earlierBeepsOverBluetooth === 0 ? qsTr( "None" )
             : [ 5, 10, 20 ].indexOf( appController.earlierBeepsOverBluetooth ) >= 0 ? String( appController.earlierBeepsOverBluetooth )
             : qsTr( "Custom" ) // a number no choice gives: a --param, a measurement
      navigates: !appController.earlierBeepsLocked
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "EarlierBeepsScreen.qml" ) )
    }

    SettingsRow
    {
      objectName: "blockedBusinessesRow"
      iconName: "block"
      lockedByAdministrator: appController.bluetoothTurnedOffByAdministrator
      title: qsTr( "Blocked businesses" )
      unavailableBecause: appController.bluetoothTurnedOffNote
      value: appController.blockedBusinesses.length > 0 ? String( appController.blockedBusinesses.length ) : qsTr( "None" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "BlockedBusinessesScreen.qml" ) )
    }
  }
}
