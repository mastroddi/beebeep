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

// Settings > Office: the network password and the circles, under one
// master switch. Off, neither applies and each keeps its own switch for the
// master's return; the two cards stay listed, dimmed, so what comes back
// can be read. The administrator's `[Office] Locked` holds the switches on,
// each with its mark; `[Circles] Names` sets the circles, shown, not edited.
//
// **The password's staged edit, moved here whole from Network**: every
// switch applies at once, the password does not reach Core on every
// keystroke -- Restore and Apply, and it is saved when the page stops being
// shown (its stack hidden: a tab left) and on Component.onDestruction
// (Back, another section chosen). appController.updateNetworkPassword()
// applies it live: the network services restart, never the app.
//
// **The saved password is asked for, once, as the page opens**
// (appController.requestNetworkPassword()): it lives in the secret store,
// never in a property, and this page keeps it only while it is open.
SettingsPage
{
  id: office_page
  objectName: "settingsOffice"
  title: qsTr( "Office" )

  property string savedNetworkPassword // requestNetworkPassword()'s answer; empty until it arrives
  readonly property bool networkSettingsChanged: use_network_password_switch.checked !== appController.localUseNetworkPassword
    || network_password_row.text.trim() !== office_page.savedNetworkPassword
  readonly property bool passwordBelowMinimum: password_meter.belowMinimum

  /** A circle whose removal is asked as its icon asks it -- the console's gui_show, for the screenshots. */
  property string removalAsked
  onRemovalAskedChanged: if( removalAsked.length > 0 ) remove_circle_dialog.ask( removalAsked )
  /** "circles": that card scrolled into view, as a swipe brings it -- the console's gui_show, for the screenshots. */
  property string scrolledTo
  onScrolledToChanged: if( scrolledTo === "circles" ) circles_scroll_timer.start()
  /** True: the "add everyone connected" question open -- the console's gui_show, for the screenshots. */
  property bool addEveryoneAsked: false
  onAddEveryoneAskedChanged: if( addEveryoneAsked ) add_everyone_dialog.ask()

  function loadNetworkSettingsFromController()
  {
    use_network_password_switch.checked = appController.localUseNetworkPassword
    network_password_row.text = office_page.savedNetworkPassword
  }

  function saveNetworkSettingsIfChanged()
  {
    if( !office_page.networkSettingsChanged || office_page.passwordBelowMinimum )
      return
    appController.updateNetworkPassword( use_network_password_switch.checked, network_password_row.text )
    office_page.savedNetworkPassword = network_password_row.text.trim() // as Core keeps it
  }

  Component.onCompleted:
  {
    office_page.loadNetworkSettingsFromController()
    appController.requestNetworkPassword()
  }

  Connections
  {
    target: appController
    function onNetworkPasswordAnswered( password )
    {
      // Not typed over meanwhile: the field shows what is saved.
      const untouched = network_password_row.text === office_page.savedNetworkPassword
      office_page.savedNetworkPassword = password
      if( untouched )
        network_password_row.text = password
    }
    // Refused by the store: nothing changed, so the page shows again what is kept (the Shell says why).
    function onNetworkPasswordNotSaved()
    {
      office_page.savedNetworkPassword = ""
      use_network_password_switch.checked = appController.localUseNetworkPassword
      appController.requestNetworkPassword()
    }
  }
  Component.onDestruction: office_page.saveNetworkSettingsIfChanged()

  Connections
  {
    target: office_page.StackView.view
    function onShownChanged()
    {
      if( !office_page.StackView.view.shown )
        office_page.saveNetworkSettingsIfChanged()
    }
  }

  // Set as the page is pushed, before its first layout: applied once it has slid in.
  Timer
  {
    id: circles_scroll_timer
    interval: 300
    onTriggered: office_page.scrollToCard( circles_section )
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      id: office_row
      objectName: "officeRow"
      iconName: "briefcase"
      lockedByAdministrator: officeController.locked
      title: qsTr( "Office" )
      subtitle: qsTr( "The network password and your circles. Turned off, you meet everyone; each keeps its own setting for when you turn it on again." )
      trailing: ToggleSwitch
      {
        objectName: "officeSwitch"
        Accessible.name: office_row.title // the row's title: the switch has no text of its own
        checked: officeController.enabled
        onToggled: officeController.setEnabled( checked )
      }
    }
  }

  // **Dimmed, never hidden, while the master is off**: each switch still
  // reads as it will be when Office is on again.
  SettingsSection
  {
    objectName: "networkPasswordSection"
    Layout.fillWidth: true
    title: qsTr( "Network password" )
    enabled: officeController.enabled
    opacity: enabled ? 1 : 0.5

    SettingsRow
    {
      iconName: "lock"
      lockedByAdministrator: officeController.locked
      title: qsTr( "Use network password" )
      subtitle: qsTr( "A password shared by every BeeBEEP on this network. Leave off if this network has no such password." )
      trailing: ToggleSwitch
      {
        id: use_network_password_switch
        objectName: "useNetworkPasswordSwitch"
        Accessible.name: qsTr( "Use network password" ) // the row's title: the switch has no text of its own
      }
    }

    // No label: the switch row above names it; the placeholder says it too.
    // enter: nothing, by decision: Apply, or leaving the page, applies the password
    FieldRow
    {
      id: network_password_row
      objectName: "networkPasswordRow"
      visible: use_network_password_switch.checked
      placeholderText: qsTr( "Network password" )
      accessibleName: qsTr( "Network password" )
      secret: true
    }

    // **The meter** (PasswordMeter.qml): only advice, unless the administrator set a minimum.
    PasswordMeter
    {
      id: password_meter
      objectName: "networkPasswordMeter"
      password: network_password_row.text
      wanted: use_network_password_switch.checked
    }

    // **Said where the password is typed**: a 5.x sends a hash of it that can be attacked, whatever BeeBEEP does
    // (BeeBEEP itself never sends one first); only where the 5.x bridge is on.
    Label
    {
      objectName: "networkPasswordLegacyNote"
      visible: use_network_password_switch.checked && appController.legacyBridgeAvailable && appController.legacyBridgeEnabled
      Layout.fillWidth: true
      Layout.leftMargin: 14
      Layout.rightMargin: 14
      textFormat: Text.PlainText
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      text: qsTr( "BeeBEEP 5.x sends a hash of this password that can be attacked. To protect it fully, update every BeeBEEP 5.x on this network." )
    }

    Item
    {
      Layout.fillWidth: true
      visible: office_page.networkSettingsChanged
      implicitHeight: apply_column.implicitHeight + 24

      ColumnLayout
      {
        id: apply_column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 8

        RowLayout
        {
          Layout.alignment: Qt.AlignHCenter
          spacing: 12

          ActionButton
          {
            objectName: "networkRestoreButton"
            //: The button that restores the default value.
            text: qsTr( "Restore" )
            onClicked: office_page.loadNetworkSettingsFromController()
          }

          ActionButton
          {
            objectName: "networkApplyButton"
            kind: "filled"
            iconName: "check"
            text: qsTr( "Apply" )
            enabled: !office_page.passwordBelowMinimum
            onClicked: office_page.saveNetworkSettingsIfChanged()
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignHCenter
          color: theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          text: qsTr( "Applying reconnects you to the network: the people you're currently talking to will briefly drop and reconnect." )
        }
      }
    }

    // A person's act on who is connected now, never a standing rule: the
    // names shown first. Only while the password applies and nothing is
    // waiting to be applied; disabled with nobody to add.
    SettingsRow
    {
      objectName: "addEveryoneRow"
      visible: officeController.passwordApplies && !office_page.networkSettingsChanged
      enabled: officeController.peopleToAddCount > 0
      iconName: "person-add"
      title: qsTr( "Add everyone connected as contacts" )
      subtitle: qsTr( "The people connected now with this network password. You see their names before they are added." )
      navigates: true
      onClicked: add_everyone_dialog.ask()
    }
  }

  // A circle is a name, and people who share one see each other. Its own
  // switch pauses them, the names kept. Each circle a row with its grey
  // remove icon; "Add a circle" opens the circles heard on this network and
  // a field for a new one. Set by the administrator's rc: shown, nothing to
  // remove or add.
  SettingsSection
  {
    id: circles_section
    objectName: "circlesSection"
    Layout.fillWidth: true
    title: qsTr( "Circles" )
    enabled: officeController.enabled
    opacity: enabled ? 1 : 0.5

    SettingsRow
    {
      id: use_circles_row
      objectName: "useCirclesRow"
      iconName: "circle"
      lockedByAdministrator: officeController.circlesPauseLocked
      title: qsTr( "Use circles" )
      subtitle: qsTr( "Turned off, you see the people who have no circles. Your circles stay here." )
      trailing: ToggleSwitch
      {
        objectName: "useCirclesSwitch"
        Accessible.name: use_circles_row.title // the row's title: the switch has no text of its own
        checked: !officeController.circlesPaused
        onToggled: officeController.setCirclesPaused( !checked )
      }
    }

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
      onClicked: office_page.StackView.view.push( Qt.resolvedUrl( "AddCircleScreen.qml" ) )
    }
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
    width: Math.min( office_page.width * 0.9, 320 )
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

    onClosed: office_page.removalAsked = "" // asked again, it opens again
  }

  // The names first, as they are when asked: whoever connects meanwhile is
  // not added unseen. The Users list's selection asks the same way.
  PeopleConfirmDialog
  {
    id: add_everyone_dialog
    objectName: "addEveryoneDialog"

    property var people: []

    function ask()
    {
      add_everyone_dialog.people = officeController.peopleToAdd()
      if( add_everyone_dialog.people.length > 0 )
        add_everyone_dialog.open()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min( office_page.width * 0.9, 360 )
    heading: qsTr( "Add %n person(s) to your contacts?", "", add_everyone_dialog.people.length )
    names: userSelection.shortNames( add_everyone_dialog.people.map( person => person.name ) )
    //: A button: the verb.
    verb: qsTr( "Add" )
    onConfirmed: officeController.addAsContacts( add_everyone_dialog.people.map( person => person.userId ) )
    onClosed: office_page.addEveryoneAsked = false // asked again, it opens again
  }
}
