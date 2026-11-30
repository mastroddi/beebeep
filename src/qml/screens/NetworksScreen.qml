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

// Every network this installation knows, pushed from
// SettingsPrivacyScreen.qml: the ones this machine is on
// right now, then the ones seen before, each with its category as the
// row's value. A row opens NetworkDetailScreen.qml.
Item
{
  id: networks_screen

  readonly property var networks: networkController.networks
  readonly property var joinedNetworks: networks.filter( function( network ) { return network.joined } )
  readonly property var knownNetworks: networks.filter( function( network ) { return !network.joined } )

  /** The kind's icon, as on the question; a network not joined now by the kind its stored name begins with. */
  function iconFor( network )
  {
    if( network.kind === "cable" || ( !network.kind && network.name.indexOf( "Ethernet" ) === 0 ) )
      return "cable"
    return network.kind === "other" ? "globe" : "wifi"
  }

  /** What a joined row says under its name: how it was decided, else its range. */
  function joinedSubtitle( network )
  {
    if( network.decidedByRule )
      return qsTr( "No router: always public" )
    //: The subject is a network.
    return network.decidedBySystem ? qsTr( "Set by Windows" ) : network.range
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Networks" )
      onBackRequested: networks_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, networks_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 14

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "On a private network, like home or the office, people you meet become your contacts. On a public one, like a café, they don't, and your contacts see less while you're there." )
        }

        // A phone recognises its Wi-Fi by its name: while it cannot be read, why, and the way to allow it.
        SettingsSection
        {
          objectName: "networksWifiNameSection"
          Layout.fillWidth: true
          visible: wifiNameAccess.available && wifiNameAccess.state !== "readable"

          SettingsRow
          {
            objectName: "wifiNameRow"
            iconName: "wifi"
            title: qsTr( "Recognize Wi-Fi networks" )
            subtitle: wifiNameAccess.state === "locationOff" ? qsTr( "Needs Location on" ) : qsTr( "Needs the precise location permission" )
          }

          Item
          {
            Layout.fillWidth: true
            implicitHeight: wifi_name_button.implicitHeight + 24

            ActionButton
            {
              id: wifi_name_button
              objectName: "wifiNameButton"
              /** Never asked: BeeBEEP's sentence, then Android's question. Refused, approximate or the location off: only the system's page changes it. */
              readonly property bool asks: wifiNameAccess.state === "notAsked"
              anchors.centerIn: parent
              kind: "filled"
              iconName: asks ? "check" : "settings"
              text: asks ? qsTr( "Allow" ) : qsTr( "Open settings" )
              onClicked: asks ? wifi_name_dialog.open() : wifiNameAccess.openSettings()
            }
          }
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          Layout.leftMargin: 4
          visible: networks_screen.networks.length === 0
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "BeeBEEP hasn't recognized any network yet." )
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: networks_screen.joinedNetworks.length > 0
          //: The subject is a network.
          title: qsTr( "Connected now" )

          Repeater
          {
            model: networks_screen.joinedNetworks

            delegate: SettingsRow
            {
              iconName: networks_screen.iconFor( modelData )
              title: modelData.title
              subtitle: networks_screen.joinedSubtitle( modelData )
              value: networkController.categoryTitle( modelData.category )
              valueColor: modelData.category === "Unclassified" ? theme.warningTextColor : theme.textSecondaryColor
              navigates: true
              onClicked: networks_screen.StackView.view.push( Qt.resolvedUrl( "NetworkDetailScreen.qml" ), { networkId: modelData.networkId } )
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          visible: networks_screen.knownNetworks.length > 0
          title: qsTr( "Known networks" )

          Repeater
          {
            model: networks_screen.knownNetworks

            delegate: SettingsRow
            {
              iconName: networks_screen.iconFor( modelData )
              title: modelData.name
              //: The subject is a network.
              subtitle: modelData.lastSeen ? qsTr( "Last used %1" ).arg( DateTimeFormat.formatSmartTimestamp( modelData.lastSeen ) ) : ""
              value: networkController.categoryTitle( modelData.category )
              navigates: true
              onClicked: networks_screen.StackView.view.push( Qt.resolvedUrl( "NetworkDetailScreen.qml" ), { networkId: modelData.networkId } )
            }
          }
        }
      }
    }
  }

  WifiNameDialog
  {
    id: wifi_name_dialog
    objectName: "networksWifiNameDialog"
    anchors.centerIn: parent
    width: Math.min( networks_screen.width * 0.9, 360 )
    closePolicy: Popup.CloseOnEscape
    onContinued: wifiNameAccess.request()
  }
}
