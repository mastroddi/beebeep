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
import "../components/DateTimeFormat.js" as DateTimeFormat

// One network, pushed from NetworksScreen.qml with a networkId: private
// or public -- or, where Windows decides, just what Windows says -- and
// the peers that became contacts here, with the action that takes them
// back (a yes/no confirmation the user opens). Re-reads on
// networkController.networksChanged() so a change made elsewhere (the
// console, the bar in Chats) shows up here too.
Item
{
  id: network_detail_screen

  property string networkId
  property var fields: ( {} )
  property var promoted: []

  function refresh()
  {
    network_detail_screen.fields = networkController.network( network_detail_screen.networkId )
    network_detail_screen.promoted = networkController.promotedUsers( network_detail_screen.networkId )
  }

  function promotedSummary()
  {
    var names = promoted.map( function( user ) { return user.displayName } )
    if( names.length <= 2 )
      return names.join( ", " )
    //: A list of names or networks; %n is the number of the rest.
    return qsTr( "%1, %2 and %n more", "", names.length - 2 ).arg( names[ 0 ] ).arg( names[ 1 ] )
  }

  Component.onCompleted: refresh()

  Connections
  {
    target: networkController
    function onNetworksChanged() { network_detail_screen.refresh() }
  }

  Connections
  {
    target: userListModel
    function onDataChanged() { network_detail_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: network_detail_screen.fields.title || ""
      subtitle: network_detail_screen.fields.joined
        //: The subject is a network.
        ? qsTr( "Connected now" )
        //: The subject is a network.
        : ( network_detail_screen.fields.lastSeen ? qsTr( "Last used %1" ).arg( DateTimeFormat.formatSmartTimestamp( network_detail_screen.fields.lastSeen ) ) : "" )
      onBackRequested: network_detail_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, network_detail_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 18

        // BeeBEEP's own answer, on every system: where Windows' category
        // was taken (decidedBySystem), the choice here takes its place.
        SettingsSection
        {
          Layout.fillWidth: true
          visible: !network_detail_screen.fields.decidedByRule

          ChoiceRow
          {
            //: The subject is a network.
            title: qsTr( "Private" )
            description: qsTr( "Home, office. People you meet here become your contacts." )
            checked: network_detail_screen.fields.category === "Private"
            onClicked: networkController.setCategory( network_detail_screen.networkId, "Private" )
          }

          ChoiceRow
          {
            //: The subject is a network.
            title: qsTr( "Public" )
            description: qsTr( "Café, station, hotel. People you meet here stay as they are, and your contacts see less while you're here." )
            checked: network_detail_screen.fields.category === "Public"
            onClicked: networkController.setCategory( network_detail_screen.networkId, "Public" )
          }
        }

        // Only link-local addresses: no choice to offer, the reason instead.
        SettingsSection
        {
          objectName: "networkDecidedByRule"
          Layout.fillWidth: true
          visible: !!network_detail_screen.fields.decidedByRule

          SettingsRow
          {
            iconName: "globe"
            title: qsTr( "No router: always public" )
            subtitle: qsTr( "This network has no router, like a cable straight to another computer or a network whose router is down. BeeBEEP cannot tell these apart, so it counts as public. Your contacts stay contacts here." )
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: !!network_detail_screen.fields.decidedBySystem

          SettingsRow
          {
            iconName: "shield"
            //: The subject is a network.
            title: qsTr( "Set by Windows" )
            subtitle: qsTr( "Windows calls this network private, so BeeBEEP does too. A choice above takes its place, and Windows' own setting does not change." )
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: network_detail_screen.promoted.length > 0
          title: qsTr( "Contacts made here" )

          SettingsRow
          {
            iconName: "users"
            title: qsTr( "%n person(s)", "", network_detail_screen.promoted.length )
            subtitle: network_detail_screen.promotedSummary()
          }

          SettingsRow
          {
            iconName: "trash"
            title: qsTr( "Remove them as contacts" )
            destructive: true
            navigates: true
            onClicked: remove_contacts_dialog.open()
          }
        }
      }
    }
  }

  ConfirmDialog
  {
    id: remove_contacts_dialog
    anchors.centerIn: parent
    width: Math.min( network_detail_screen.width * 0.9, 320 )
    heading: qsTr( "Remove them as contacts" )
    actions: ConfirmAction
    {
      text: qsTr( "Remove" )
      accessibleName: qsTr( "Remove them as contacts" )
      destructive: true
      onTriggered: networkController.revertPromotions( network_detail_screen.networkId )
    }
    modal: true

    PlainLabel
    {
      width: remove_contacts_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "The %n person(s) who became your contacts on this network will no longer be contacts. People you made contacts yourself stay.", "", network_detail_screen.promoted.length )
    }
  }
}
