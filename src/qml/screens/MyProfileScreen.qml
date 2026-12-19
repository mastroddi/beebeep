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

// Your profile: the You tab itself on a computer or a tablet, and on a
// phone the page You's identity row opens (YouScreen.qml), with Back. A
// read-only mirror of ContactDetailScreen.qml's own field layout, just
// sourced from appController's local-identity properties instead of
// userListModel.userAsMap() -- no online/last-seen line here, unlike a
// peer's own detail screen: this is always "you", trivially always "now".
// The header's "Edit" action pushes HomeScreen.qml -- the same
// profile-editing form FirstRunScreen.qml itself already reuses for the
// one-time review, reached here again for any later edit; the camera badge
// on the avatar changes the picture right away (appController.updateAvatar(),
// same as AvatarPicker.qml's own badge -- a picture is one complete action,
// nothing to stage).
//
// Identity fields (display name, name/contact/color, avatar), your status
// where this is the tab itself (OwnStatusSection.qml), the
// circles (read here, set in Settings > Privacy) and one "Your address"
// row -- Preferences/Network/Log are Settings' sections, more than belongs
// on an identity screen. "Your address" is here: unlike a settings toggle,
// it is exactly the kind of thing this screen's own "read it and tell a
// friend" purpose already covers -- see
// appController.localPrimaryNetworkAddress()'s own doc comment for why it
// shows one best-guess address here, never SettingsNetworkScreen.qml's fuller
// per-interface list.
Item
{
  id: profile_screen

  /** The root of its tab (a computer's You), not a page pushed over You's list (a phone's). */
  readonly property bool isTabRoot: profile_screen.StackView.index <= 0

  /** file_url under the avatar's crop screen, as the camera badge leads to it (the console's gui_show); the screen, or null for no picture. */
  function cropAvatar( file_url )
  {
    avatar_photo_chooser.crop( file_url, "" )
    return avatar_photo_chooser.cropScreen
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    // The tab's own header at its root; a page's, with Back, where You's list opened it (a phone).
    ScreenHeader
    {
      Layout.fillWidth: true
      visible: profile_screen.isTabRoot
      title: qsTr( "You" )

      actions: [
        IconButton
        {
          name: "edit"
          text: qsTr( "Edit" )
          onClicked: profile_screen.StackView.view.showDetail( Qt.resolvedUrl( "HomeScreen.qml" ) )
        }
      ]
    }

    PageHeader
    {
      Layout.fillWidth: true
      visible: !profile_screen.isTabRoot
      title: qsTr( "Your profile" )
      onBackRequested: profile_screen.StackView.view.back()

      actions: [
        IconButton
        {
          name: "edit"
          text: qsTr( "Edit" )
          onClicked: profile_screen.StackView.view.showDetail( Qt.resolvedUrl( "HomeScreen.qml" ) )
        }
      ]
    }

    Flickable
    {
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, profile_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        Item
        {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: theme.avatarProfileSize
          Layout.preferredHeight: theme.avatarProfileSize

          AvatarImage
          {
            anchors.fill: parent
            userId: appController.localUserId
            avatarVersion: appController.localAvatarVersion
            displayName: appController.localDisplayName
            colorHex: appController.localColorHex
          }

          Rectangle
          {
            width: 36
            height: 36
            radius: 18
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: -2
            anchors.bottomMargin: -2
            color: theme.accentColor
            border.width: 3
            border.color: theme.backgroundColor

            Icon
            {
              anchors.centerIn: parent
              name: "camera"
              size: 18
              color: theme.textOnAccentColor
            }

            MouseArea
            {
              anchors.fill: parent
              cursorShape: Qt.PointingHandCursor
              onClicked: avatar_photo_chooser.open()
            }
          }
        }

        PlainLabel
        {
          objectName: "myProfileName"
          // Wrapped, a single long word too: at its whole length it would widen the page past the window.
          Layout.fillWidth: true
          Layout.topMargin: -6
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.Wrap
          text: appController.localDisplayName
          font.bold: true
          font.pointSize: theme.fontSizeBody + 6
          color: theme.textPrimaryColor
        }

        // Under the name, as on a phone's You: the one thing here that changes many times a day.
        OwnStatusSection
        {
          Layout.fillWidth: true
          visible: profile_screen.isTabRoot
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Info" )
          // Hidden outright when every field is blank -- an empty card
          // says nothing a missing one doesn't.
          visible: !!appController.localFirstName || !!appController.localLastName || !!appController.localBirthDate
            || !!appController.localEmail || !!appController.localPhoneNumber || !!appController.localLocation || !!appController.localInfo

          InfoRow { label: qsTr( "First name" ); value: appController.localFirstName }
          InfoRow { label: qsTr( "Last name" ); value: appController.localLastName }
          InfoRow { label: qsTr( "Birth date" ); value: appController.birthDateText( appController.localBirthDate ) }
          InfoRow { label: qsTr( "Email" ); value: appController.localEmail }
          InfoRow { label: qsTr( "Phone number" ); value: appController.localPhoneNumber }
          //: A profile field: the place where the person is, not the phone's Location setting.
          InfoRow { label: qsTr( "Location" ); value: appController.localLocation }
          InfoRow { label: qsTr( "Info" ); value: appController.localInfo }
        }

        // The circles are part of what others see of us, but they are set
        // in one place only: the row opens Settings > Office's card.
        SettingsSection
        {
          objectName: "profileCirclesSection"
          Layout.fillWidth: true
          title: qsTr( "Circles" )

          SettingsRow
          {
            objectName: "profileCirclesRow"
            iconName: "circle"
            title: circlesController.circles.length > 0 ? circlesController.circles.join( ", " ) : qsTr( "You are not in any circle" )
            // A link knows nothing of the option it opens: a lock shows on Office, never here.
            navigates: true
            onClicked: profile_screen.StackView.view.openSettingsSection( "screens/SettingsOfficeScreen.qml", "settingsOffice" )
          }
        }

        // So the user can read this off and tell a friend outside this
        // LAN's own broadcast/multicast reach how to find them -- one
        // best-guess address (appController.localPrimaryNetworkAddress(),
        // its own doc comment covers the heuristic/fallback), not every
        // address a network interface reports: that fuller list belongs
        // on SettingsNetworkScreen.qml (Settings > Network), where it already
        // lives, not repeated here for a screen that just wants one
        // headline value to read aloud.
        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Your address" )

          SettingsRow
          {
            id: own_address_row
            objectName: "ownAddressRow"
            readonly property string address: appController.localPrimaryNetworkAddress()
            // What the copy icon puts on the clipboard: written as a host
            // field takes it, an IPv6 address in brackets before its port.
            readonly property string copyText: address.length === 0 ? ""
              : appController.localListenPort > 0 ? ( address.indexOf( ":" ) >= 0 ? "[" + address + "]" : address ) + ":" + appController.localListenPort
              : address
            iconName: "wifi"
            // "<address> : <port>" is built directly, not through a
            // qsTr(): the join carries no words, so a translator would
            // only ever copy it back verbatim (see Main.qml's own title).
            // What *is* translatable here is the stand-in for a port that
            // has none yet.
            title: address.length > 0
              ? address + " : " + ( appController.localListenPort > 0 ? appController.localListenPort : qsTr( "not started yet" ) )
              : qsTr( "No reachable network address found yet." )
            subtitle: address.length > 0 ? qsTr( "Tell it to someone who can't find you automatically." ) : ""

            // Copied as it is read; "Copied" where the tap was, and said to a screen reader.
            trailing: CopyButton
            {
              objectName: "copyOwnAddressButton"
              visible: own_address_row.copyText.length > 0
              value: own_address_row.copyText
              valueName: qsTr( "Your address" )
            }
          }
        }
      }
    }
  }

  AvatarPhotoChooser
  {
    id: avatar_photo_chooser
    onChosen: function( png_bytes ) { appController.updateAvatar( png_bytes ) }
  }
}
