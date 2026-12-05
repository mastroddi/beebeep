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
// invitations, the contacts not seen for a while, the networks that decide
// who counts as a contact, and the circles -- whom, of those on this
// network, one sees at all.
SettingsPage
{
  id: privacy_page
  objectName: "settingsPrivacy"
  title: qsTr( "Privacy" )

  /** A circle whose removal is asked as its icon asks it -- the console's gui_show, for the screenshots. */
  property string removalAsked
  onRemovalAskedChanged: if( removalAsked.length > 0 ) remove_circle_dialog.ask( removalAsked )
  /** "circles" or "nearby": that card scrolled into view, as a swipe brings it -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "circles" || scrolledTo === "nearby" ) circles_scroll_timer.start()

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: circles_scroll_timer
    interval: 300
    onTriggered: privacy_page.scrollToCard( privacy_page.scrolledTo === "nearby" ? nearby_section : circles_section )
  }

  // The network this machine is on and its category, under the Networks row.
  function currentNetworkSummary( networks )
  {
    for( var i = 0; i < networks.length; ++i )
    {
      if( networks[ i ].joined )
        return qsTr( "%1 · %2" ).arg( networks[ i ].name ).arg( networkController.categoryTitle( networks[ i ].category ) )
    }
    return ""
  }

  // Everything this card holds turns on who is a contact: what they see,
  // whose invitations arrive, and the networks that make one.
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
      title: qsTr( "Who can recognize me over Bluetooth" )
      value: appController.bluetoothRecognisedBy === "Nobody" ? qsTr( "Nobody" )
             : appController.bluetoothRecognisedBy === "ContactsAndGroupMembers" ? qsTr( "Contacts and group members" )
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
          inputMethodHints: Qt.ImhDigitsOnly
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
          inputMethodHints: Qt.ImhDigitsOnly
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

    SettingsRow
    {
      iconName: "wifi"
      title: qsTr( "Networks" )
      subtitle: privacy_page.currentNetworkSummary( networkController.networks )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "NetworksScreen.qml" ) )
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

    SettingsRow
    {
      id: hear_people_row
      objectName: "hearPeopleNearbyRow"
      iconName: "bluetooth"
      lockedByAdministrator: appController.hearPeopleNearbyLocked
      title: qsTr( "Hear people nearby over Bluetooth" )
      subtitle: qsTr( "BEEPs from people who are not your contacts. Your device passes them on too. A contact's BEEP and a call for help always reach you." )
      trailing: ToggleSwitch
      {
        objectName: "hearPeopleNearbySwitch"
        Accessible.name: hear_people_row.title // the row's title: the switch has no text of its own
        checked: appController.hearsPeopleNearbyOverBluetooth
        onToggled: appController.updateHearsPeopleNearbyOverBluetooth( checked )
      }
    }

    SettingsRow
    {
      id: show_businesses_row
      objectName: "showBusinessesRow"
      iconName: "flag"
      lockedByAdministrator: appController.showBusinessesLocked
      title: qsTr( "Show announcements from businesses" )
      subtitle: qsTr( "Offers and news from businesses nearby, shown in BEEP. Your device passes them on too." )
      trailing: ToggleSwitch
      {
        objectName: "showBusinessesSwitch"
        Accessible.name: show_businesses_row.title // the row's title: the switch has no text of its own
        checked: appController.showsBusinessesAnnouncements
        onToggled: appController.updateShowsBusinessesAnnouncements( checked )
      }
    }

    // One choice, never a number: Near, Normal or Far. Set by the rc's meshPublicBeepHopLimit: the mark, not editable.
    SettingsRow
    {
      objectName: "beepDistanceRow"
      iconName: "walkie-talkie"
      lockedByAdministrator: appController.beepDistanceLocked
      title: qsTr( "How far your BEEPs travel over Bluetooth" )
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
      lockedByAdministrator: appController.earlierBeepsLocked
      title: qsTr( "Earlier BEEPs over Bluetooth" )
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
      title: qsTr( "Blocked businesses" )
      value: appController.blockedBusinesses.length > 0 ? String( appController.blockedBusinesses.length ) : qsTr( "None" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "BlockedBusinessesScreen.qml" ) )
    }
  }

  // A circle is a name, and people who share one see each other. Each
  // circle a row with its grey remove icon; "Add a circle" opens the
  // circles heard on this network and a field for a new one. Set by the
  // administrator's rc: shown, nothing to remove or add.
  SettingsSection
  {
    id: circles_section
    objectName: "circlesSection"
    Layout.fillWidth: true
    title: qsTr( "Circles" )

    Repeater
    {
      model: circlesController.circles

      SettingsRow
      {
        required property string modelData
        required property int index

        objectName: "circleRow"
        iconName: "circle"
        title: modelData
        // Past the tenth: kept and shown, never announced -- said in words, never by colour alone.
        subtitle: index >= circlesController.announcedCount ? qsTr( "Not used: only your first ten circles count." ) : ""
        lockedByAdministrator: circlesController.locked
        // The icon keeps its 44-px target, overhanging the row's own
        // margins: the row stays as tall as "Add a circle" under it.
        trailing: Item
        {
          visible: !circlesController.locked // the administrator's mark in its place
          implicitWidth: visible ? remove_button.implicitWidth : 0
          implicitHeight: 24

          IconButton
          {
            id: remove_button
            objectName: "removeCircleButton"
            anchors.centerIn: parent
            visible: !circlesController.locked
            subtle: true
            name: "close"
            text: qsTr( "Remove %1" ).arg( modelData )
            onClicked: remove_circle_dialog.ask( modelData )
          }
        }
      }
    }

    // Locked with no circles: the card still says what is in force.
    SettingsRow
    {
      objectName: "noCirclesRow"
      visible: circlesController.locked && circlesController.circles.length === 0
      iconName: "circle"
      title: qsTr( "You are not in any circle" ) // as the profile says it
    }

    SettingsRow
    {
      objectName: "addCircleRow"
      visible: !circlesController.locked
      iconName: "plus"
      title: qsTr( "Add a circle" )
      navigates: true
      onClicked: privacy_page.StackView.view.push( Qt.resolvedUrl( "AddCircleScreen.qml" ) )
    }

    // Circles count on private networks only, unless the person (or the administrator's rc) says every network:
    // their tokens then go out there too, and whoever knows a circle's name can test them, which the caption says.
    SettingsRow
    {
      id: circles_on_every_network_row
      objectName: "circlesOnEveryNetworkRow"
      iconName: "globe"
      lockedByAdministrator: circlesController.onEveryNetworkLocked
      title: qsTr( "Use circles on public networks too" )
      subtitle: qsTr( "Anyone on those networks who knows a circle's name can tell whether you are in it." )
      trailing: ToggleSwitch
      {
        objectName: "circlesOnEveryNetworkSwitch"
        Accessible.name: circles_on_every_network_row.title // the row's title: the switch has no text of its own
        checked: circlesController.onEveryNetwork
        onToggled: circlesController.onEveryNetwork = checked
      }
    }
  }

  // A circle removed hides whoever shares only that one with us: asked first.
  ConfirmDialog
  {
    id: remove_circle_dialog
    objectName: "removeCircleDialog"

    property string circle

    function ask( name )
    {
      remove_circle_dialog.circle = name
      remove_circle_dialog.open()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min( privacy_page.width * 0.9, 320 )
    heading: qsTr( "Remove %1" ).arg( remove_circle_dialog.circle )
    actions: ConfirmAction
    {
      text: qsTr( "Remove" )
      accessibleName: qsTr( "Remove the circle %1" ).arg( remove_circle_dialog.circle )
      destructive: true
      onTriggered: circlesController.remove( remove_circle_dialog.circle )
    }

    PlainLabel
    {
      // availableWidth, not parent.width -- GroupDetailScreen.qml's leave_group_dialog says why.
      width: remove_circle_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: circlesController.circles.length > 1
            ? qsTr( "You will no longer see the people who share only this circle with you." )
            : qsTr( "It is your last circle: you will see only the people who have none." )
    }

    onClosed: privacy_page.removalAsked = "" // asked again, it opens again
  }

  PlainLabel
  {
    objectName: "circlesExplanation"
    Layout.fillWidth: true
    Layout.topMargin: -10 // under its card, closer than the next card
    Layout.leftMargin: 14
    Layout.rightMargin: 14
    wrapMode: Text.WordWrap
    font.pointSize: theme.fontSizeCaption
    color: theme.textSecondaryColor
    text: qsTr( "You see only the people who share a circle with you. With no circles you see those who have none." )
  }
}
