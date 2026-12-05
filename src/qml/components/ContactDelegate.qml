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
import "DateTimeFormat.js" as DateTimeFormat
import "PresenceText.js" as PresenceText

// One row in ContactsScreen.qml's ListView, bound to UserListModel's roles
// (see src/ui/UserListModel.h), on the same row pattern as
// ChatListDelegate.qml. Tapping a row opens the private chat with this user
// directly (chatId == userId for a private chat -- ChatListModel never
// materializes one as a separate Group row, see its own class comment), at
// every width. The user's details open from the (i) at the row's end
// (detailsRequested()), or from the row's context menu -- a right click,
// or a long press by touch (contextMenuRequested(), ContextMenu.qml) --
// and from inside the chat, via ConversationScreen.qml's tappable header.
//
// Presence reads two ways at once: the avatar is desaturated (full
// grayscale, see AvatarImage.qml's own `desaturated` doc comment) while
// offline and full color while online, and the second line is either
// "Online" (green) or, offline, the last-connection date/time in secondary
// text -- never both. A peer still online whose links stopped answering
// (Core::isUserNotResponding()) keeps its colour and says "Not responding"
// in secondary text: runtime only, never "Away", nothing the peer
// declared. A peer not linked to us but reported by a relay keeps its
// colour too and says "Online through Massimo": writing to it works.
// A peer online with Bluetooth its only link says "Online via Bluetooth"
// in the online colour -- it is online, the words say how -- and its
// avatar carries the Bluetooth badge on the lower left.
// A contact recognised over Bluetooth one hop away, neither of those,
// says "Nearby over Bluetooth" after a Bluetooth glyph, in the accent and
// medium weight so it stands out from "Last seen", avatar still grey with
// the Bluetooth badge outlined: a hint that they are near, never "Online"
// (anyone can repeat what a phone puts on the air), and no distance.
// **Deliberately no online dot** on the avatar: it said again
// what the colour and the second line already say.
//
// A contact carries a mark on its avatar's bottom corner, the people glyph of
// a contact's detail: filled in the accent while it counts as a Contact
// right now, outlined grey while it is stored as one but counts as
// Discovered here (a public network, or its key changed) -- and then the
// second line says why. Discovered, the normal state, has no mark. No word
// after the name: beside "Last seen: ..." the name has no room left.
//
// A contact's presence status shows on the same mark, never a second badge:
// red with the people glyph while Busy, red with the phone while in a call,
// filled grey for a status a newer BeeBEEP sent -- filled, so it never reads
// as the outlined "Contact paused" -- and its word takes "Online"'s place:
// shape, colour and word together.
ItemDelegate
{
  id: contact_delegate

  // A screen reader says whom the row opens a chat with.
  Accessible.name: model.displayName
  // What the second line and the avatar's mark show, in words.
  Accessible.description: [ model.isOnline ? ( contact_delegate.presenceWord.length > 0 ? contact_delegate.presenceWord : contact_delegate.onlineWord ) : contact_delegate.relayedLine.length > 0 ? contact_delegate.relayedLine : contact_delegate.nearbyLine,
                            !model.isContact ? "" : model.isEffectiveContact ? qsTr( "Contact" ) : qsTr( "Contact paused" ) ]
                          .filter( part => part.length > 0 ).join( ", " )

  // Online: how, when Bluetooth is all that carries it.
  //: A user's status when they are online and only Bluetooth connects you, no Wi-Fi or network.
  readonly property string onlineWord: model.isOverBluetooth ? qsTr( "Online via Bluetooth" ) : qsTr( "Online" )
  // The presence status's word ("Busy", "In a call"), empty while Available or not a contact that counts.
  readonly property string presenceWord: PresenceText.word( model.presence )
  // Reached only through a relay: its second line, empty otherwise.
  //: A user's status when only another BeeBEEP passes our messages on: %1 is the name of whoever runs that BeeBEEP.
  readonly property string relayedLine: !model.isOnline && model.relayName.length > 0 ? qsTr( "Online through %1" ).arg( model.relayName ) : ""
  // Recognised over Bluetooth and neither online nor relayed: its second line, empty otherwise.
  //: A contact's status when their phone or computer is heard one Bluetooth hop away, with no connection: a hint that they are near, not that they are online.
  readonly property string nearbyLine: !model.isOnline && relayedLine.length === 0 && model.isNearby ? qsTr( "Nearby over Bluetooth" ) : ""

  /** The (i) pressed, or the row swiped toward its trailing side: the user's details. */
  signal detailsRequested()
  /** A right click or a long press at x, y in the row: its context menu. */
  signal contextMenuRequested( real x, real y )
  /** Files dropped on the contact: its private chat opens with them in the strip. */
  signal filesDropped( var urls )

  width: ListView.view ? ListView.view.width : implicitWidth
  padding: 0
  topPadding: 10
  bottomPadding: 10
  // The (i)'s own touch target is the trailing margin; padding does not
  // mirror by itself under a right-to-left layout.
  leftPadding: LayoutMirroring.enabled ? 4 : 16
  rightPadding: LayoutMirroring.enabled ? 16 : 4

  // A finger drawing the row toward the leading side's opposite -- left on a
  // left-to-right layout, right when mirrored -- uncovers the (i) behind
  // it; let go past a third of the row, the details open, as WhatsApp's
  // swipe on a message opens its Info. Touch only: a mouse has the (i) and
  // the right click. Never in place of the (i), which the keyboard, a
  // screen reader and anyone who does not guess the gesture still need.
  /** How far the row is drawn, in pixels, 0 at rest. */
  property real swipePulled: 0
  readonly property real swipeOpensAt: width / 3
  readonly property int swipeSign: LayoutMirroring.enabled ? 1 : -1

  Behavior on swipePulled { enabled: !details_swipe.active; NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

  DragHandler
  {
    id: details_swipe
    objectName: "detailsSwipe"
    target: null
    yAxis.enabled: false
    acceptedDevices: PointerDevice.TouchScreen
    onTranslationChanged: contact_delegate.swipePulled = Math.min( contact_delegate.width / 2, Math.max( 0, translation.x * contact_delegate.swipeSign ) )
    onActiveChanged:
    {
      if( active )
        return
      const opens = contact_delegate.swipePulled >= contact_delegate.swipeOpensAt
      contact_delegate.swipePulled = 0
      if( opens )
        contact_delegate.detailsRequested()
    }
  }

  background: Rectangle
  {
    color: contact_delegate.down ? theme.accentSoftColor : theme.surfaceColor

    // What the swipe uncovers, on the trailing side: the (i), lit once letting go opens the details.
    Rectangle
    {
      objectName: "detailsSwipeReveal"
      visible: contact_delegate.swipePulled > 0
      width: contact_delegate.swipePulled
      anchors.top: parent.top
      anchors.bottom: parent.bottom
      anchors.right: parent.right
      color: contact_delegate.swipePulled >= contact_delegate.swipeOpensAt ? theme.accentColor : theme.accentSoftColor

      Icon
      {
        anchors.centerIn: parent
        name: "info"
        color: contact_delegate.swipePulled >= contact_delegate.swipeOpensAt ? theme.textOnAccentColor : theme.accentColor
        Accessible.ignored: true
      }
    }

    Rectangle
    {
      height: 1
      anchors.left: parent.left
      anchors.leftMargin: contact_delegate.leftPadding + theme.avatarListSize + 12
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      color: theme.dividerColor
    }
  }

  contentItem: RowLayout
  {
    transform: Translate { x: contact_delegate.swipeSign * contact_delegate.swipePulled }
    spacing: 12

    Item
    {
      Layout.preferredWidth: theme.avatarListSize
      Layout.preferredHeight: theme.avatarListSize
      Layout.alignment: Qt.AlignVCenter

      AvatarImage
      {
        anchors.fill: parent
        userId: model.userId
        avatarVersion: model.avatarVersion
        displayName: model.displayName
        colorHex: model.colorHex
        desaturated: !model.isOnline && contact_delegate.relayedLine.length === 0
      }

      // Left, where the contact mark on the right leaves room (mirrored right to left).
      BluetoothBadge
      {
        visible: ( model.isOnline && model.isOverBluetooth ) || contact_delegate.nearbyLine.length > 0
        outlined: !model.isOnline
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: -2
        anchors.bottomMargin: -2
      }

      Rectangle
      {
        objectName: "contactMark"
        visible: model.isContact
        width: 18
        height: 18
        radius: 9
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -2
        anchors.bottomMargin: -2
        // The glyph reads at 4.5:1 or more on every fill, in both themes (PresenceText.markGlyphColor()).
        color: !model.isEffectiveContact ? theme.surfaceColor : PresenceText.markColor( model.presence, theme )
        border.width: model.isEffectiveContact ? 2 : 1
        border.color: model.isEffectiveContact ? theme.surfaceColor : theme.textSecondaryColor

        Icon
        {
          objectName: "contactMarkGlyph"
          anchors.centerIn: parent
          name: model.isEffectiveContact ? PresenceText.markIcon( model.presence ) : "users"
          size: 11
          color: model.isEffectiveContact ? PresenceText.markGlyphColor( model.presence, theme ) : theme.textSecondaryColor
          Accessible.ignored: true
        }
      }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 3

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 8

        PlainLabel
        {
          objectName: "contactNameLabel"
          horizontalAlignment: Text.AlignLeft
          Layout.fillWidth: !model.isLegacy && !model.isBlocked
          // Rounded up: a fractional implicit width ("Anna" in DemiBold) came out a pixel short and elided.
          Layout.maximumWidth: Math.ceil( implicitWidth )
          text: model.displayName
          color: theme.textPrimaryColor
          font.weight: Font.DemiBold
          // A second line before eliding, at the system's largest text sizes.
          wrapMode: Text.Wrap
          maximumLineCount: 2
          elide: Text.ElideRight
        }

        // A peer reached through the BeeBEEP 5.x bridge: its "5.x" tag.
        // ContactDetailScreen.qml's note says what it means.
        LegacyTag
        {
          visible: model.isLegacy
          personName: model.displayName
          version: model.legacyVersion
        }

        // Blocked: its connections are refused until it is unblocked
        // from its detail screen -- the one tag in the danger colour.
        Rectangle
        {
          visible: model.isBlocked
          implicitWidth: blocked_tag_label.implicitWidth + 16
          implicitHeight: blocked_tag_label.implicitHeight + 2
          radius: height / 2
          color: "transparent"
          border.width: 1
          border.color: theme.dangerColor

          Label
          {
            id: blocked_tag_label
            textFormat: Text.PlainText
            anchors.centerIn: parent
            text: qsTr( "Blocked" ) // fits: one word, the pill sized to it; the name beside it elides
            font.pointSize: theme.fontSizeCaption
            font.weight: Font.DemiBold
            color: theme.dangerColor
          }
        }

        // Always there: with no tag and no second line, nothing else in the
        // row could take the spare width, and the layout would spread it on
        // both sides of the name, out of column with the others.
        Item { Layout.fillWidth: true }
      }

      PlainLabel
      {
        objectName: "contactOnlineLabel"
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        visible: model.isOnline
        text: model.isNotResponding
          ? qsTr( "Not responding" )
          : contact_delegate.presenceWord.length > 0
            ? contact_delegate.presenceWord
          : !model.isContact || model.isEffectiveContact
            ? contact_delegate.onlineWord
            : model.contactSuspended
              ? qsTr( "Online · contact paused: security key changed" )
              : qsTr( "Online · contact paused on this network" )
        color: model.isNotResponding ? theme.textSecondaryColor
             : model.presence.length > 0 ? PresenceText.wordColor( model.presence, theme )
             : !model.isContact || model.isEffectiveContact ? theme.onlineTextColor : theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        wrapMode: Text.WordWrap
      }

      PlainLabel
      {
        objectName: "contactRelayedLabel"
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        visible: contact_delegate.relayedLine.length > 0
        text: contact_delegate.relayedLine
        color: theme.onlineTextColor
        font.pointSize: theme.fontSizeCaption
        wrapMode: Text.WordWrap
      }

      RowLayout
      {
        Layout.fillWidth: true
        visible: contact_delegate.nearbyLine.length > 0
        spacing: 4

        Icon
        {
          Layout.alignment: Qt.AlignTop
          name: "bluetooth"
          size: 14
          color: theme.accentColor
          Accessible.ignored: true
        }

        PlainLabel
        {
          objectName: "contactNearbyLabel"
          horizontalAlignment: Text.AlignLeft
          Layout.fillWidth: true
          text: contact_delegate.nearbyLine
          color: theme.accentColor
          font.pointSize: theme.fontSizeCaption
          font.weight: Font.Medium
          wrapMode: Text.WordWrap
        }
      }

      PlainLabel
      {
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        visible: !model.isOnline && contact_delegate.relayedLine.length === 0 && contact_delegate.nearbyLine.length === 0 && !!model.lastConnection
        text: qsTr( "Last seen: %1" ).arg( DateTimeFormat.formatSmartTimestamp( model.lastConnection ) )
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        // A second line before eliding, at the system's largest text sizes.
        wrapMode: Text.WordWrap
        maximumLineCount: 2
        elide: Text.ElideRight
      }
    }

    IconButton
    {
      objectName: "viewDetailsButton"
      Layout.alignment: Qt.AlignVCenter
      name: "info"
      text: qsTr( "View details" )
      subtle: true
      onClicked: contact_delegate.detailsRequested()
    }
  }

  onPressAndHold: contact_delegate.contextMenuRequested( pressX, pressY )

  TapHandler
  {
    acceptedButtons: Qt.RightButton
    // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
    // event, so a finger's tap would open it too (a touch has the long press).
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
    onTapped: function( event_point ) { contact_delegate.contextMenuRequested( event_point.position.x, event_point.position.y ) }
  }

  // Files dropped on a contact open its private chat with them in the strip, waiting for Send (FileDropArea.qml).
  FileDropArea
  {
    anchors.fill: parent
    compact: true
    chatId: model.userId
    chatTitle: model.displayName
    onFilesDropped: ( urls ) => contact_delegate.filesDropped( urls )
  }
}
