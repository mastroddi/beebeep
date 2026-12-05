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

// The You tab on a phone: your own space, as WhatsApp's "You" tab on an
// iPhone. On top the identity row -- the avatar, the display name and the
// address under it, one button that opens your profile
// (MyProfileScreen.qml, its Edit and the camera badge there) -- then
// Settings' sections, the same list the Settings tab shows on a computer
// (SettingsSectionList.qml), each pushing its page over this list; About
// stays the last.
//
// **Deliberately a phone's alone**: a computer or a tablet keeps Settings on
// the rail beside You, and its You tab is the profile itself (Shell.qml
// chooses the tab's screen by the device, never by the window's width: a
// turned phone keeps Settings here).
Item
{
  id: you_screen

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    ScreenHeader
    {
      Layout.fillWidth: true
      title: qsTr( "You" )
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 28
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, you_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 12
        spacing: 18

        // The identity row: who you are and where others find you, one tap to your profile.
        SettingsSection
        {
          Layout.fillWidth: true

          AbstractButton
          {
            id: identity_row
            objectName: "youProfileRow"
            readonly property string address: appController.localPrimaryNetworkAddress()
            Layout.fillWidth: true
            implicitHeight: Math.max( theme.touchTargetSize + 8, identity_layout.implicitHeight + 24 )
            focusPolicy: Qt.TabFocus
            Accessible.role: Accessible.Button
            //: The You tab's first row, read by a screen reader; %1 is the local user's display name.
            Accessible.name: qsTr( "Your profile, %1" ).arg( appController.localDisplayName )
            Accessible.description: identity_address.text
            Accessible.onPressAction: identity_row.clicked()
            Keys.onReturnPressed: identity_row.clicked()
            Keys.onEnterPressed: identity_row.clicked()
            onClicked: you_screen.StackView.view.showDetail( Qt.resolvedUrl( "MyProfileScreen.qml" ) )

            background: Rectangle
            {
              color: identity_row.pressed ? theme.accentSoftColor : "transparent"
              radius: theme.cardRadius
            }

            contentItem: RowLayout
            {
              id: identity_layout
              spacing: 14

              AvatarImage
              {
                Layout.leftMargin: 14
                Layout.preferredWidth: 56
                Layout.preferredHeight: 56
                userId: appController.localUserId
                avatarVersion: appController.localAvatarVersion
                displayName: appController.localDisplayName
                colorHex: appController.localColorHex
              }

              ColumnLayout
              {
                Layout.fillWidth: true
                spacing: 2

                PlainLabel
                {
                  Layout.fillWidth: true
                  text: appController.localDisplayName
                  font.bold: true
                  font.pointSize: theme.fontSizeBody + 2
                  color: theme.textPrimaryColor
                  horizontalAlignment: Text.AlignLeft
                  wrapMode: Text.Wrap
                }

                PlainLabel
                {
                  id: identity_address
                  Layout.fillWidth: true
                  // The address as the profile reads it, its port beside it; the stand-in while there is none yet.
                  text: identity_row.address.length > 0
                        ? identity_row.address + ( appController.localListenPort > 0 ? " : " + appController.localListenPort : "" )
                        : qsTr( "No reachable network address found yet." )
                  font.pointSize: theme.fontSizeCaption
                  color: theme.textSecondaryColor
                  horizontalAlignment: Text.AlignLeft
                  wrapMode: Text.Wrap
                }
              }

              Icon
              {
                Layout.rightMargin: 14
                name: "chevron-right"
                mirrorInRtl: true
                size: 18
                color: theme.textDisabledColor
              }
            }

            // The keyboard's focus: a ring inside the row in the accent colour, as a SettingsRow's.
            Rectangle
            {
              objectName: "focusRing"
              visible: identity_row.activeFocus
              anchors.fill: parent
              anchors.margins: 2
              radius: 4
              color: "transparent"
              border.width: 2
              border.color: theme.accentColor
            }
          }
        }

        // Our own status: Available, Busy for a few hours, or In a call
        // (BeeBEEP's, while a call is on). Busy always ends by itself.
        SettingsSection
        {
          Layout.fillWidth: true

          SettingsRow
          {
            id: status_row
            objectName: "youStatusRow"
            iconName: PresenceText.markIcon( appController.ownPresence )
            title: qsTr( "My status" )
            value: PresenceText.ownLine( appController.ownPresence, appController.ownBusyEndsAt )
            valueColor: PresenceText.wordColor( appController.ownPresence, theme )
            navigates: true
            showsChevron: false
            onClicked: status_menu.popupAt( status_row, 0, status_row.height )
          }
        }

        SettingsSectionList
        {
          Layout.fillWidth: true
          onSectionChosen: function( page ) { you_screen.StackView.view.showDetail( page ) }
        }
      }
    }
  }

  // Available while Busy; Busy for each length offered.
  ContextMenu
  {
    id: status_menu
    objectName: "youStatusMenu"
    entries:
    {
      const list = []
      if( appController.ownPresence === "busy" )
        list.push( { action: "available", text: PresenceText.ownLine( "", null ), icon: "check" } )
      const hours = appController.busyHoursChoices
      for( let i = 0; i < hours.length; ++i )
        list.push( { action: "busy:" + hours[ i ], text: PresenceText.busyForHours( hours[ i ] ), icon: "clock" } )
      return list
    }
    onTriggered: function( action )
    {
      if( action === "available" )
        appController.setAvailable()
      else if( action.startsWith( "busy:" ) )
        appController.setBusyForHours( parseInt( action.substring( 5 ) ) )
    }
  }
}
