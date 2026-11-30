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

// Pushed by ConversationScreen.qml's message_list_view.openMessageInfo()
// (MessageBubble.qml's own swipe-left gesture) with a messageUuid
// property. Reads chatMessageListModel.messageInfo() rather than taking
// its own copy of the message's fields, so a receipt-state transition
// landing while this screen is open (a Delivered turning into Read, say)
// is picked up the same way GroupDetailScreen.qml's own refresh() reacts
// to chatListModel's dataChanged/modelReset. An empty map (message no
// longer among the currently loaded rows, see messageInfo()'s own doc
// comment) just renders an empty screen rather than crashing on undefined
// fields -- every binding below already falls back to a safe default the
// same way GroupDetailScreen.qml's own fields bindings do.
Item
{
  id: message_info_screen

  property var messageUuid: undefined
  property var fields: ( {} )

  function refresh()
  {
    message_info_screen.fields = chatMessageListModel.messageInfo( message_info_screen.messageUuid )
  }

  function stateLabel( state )
  {
    switch( state )
    {
    case 1: return qsTr( "Sent" );
    case 2: return qsTr( "Delivered" );
    case 3: return qsTr( "Read" );
    case 4: return qsTr( "Not delivered" ); // the one word for Failed, in every chat
    default: return qsTr( "Pending" ); // ReceiptState::Pending -- not dispatched yet
    }
  }

  // The timestamp that actually matters for a given state: Read implies
  // Delivered already happened, but the read moment is the more relevant
  // one to show next to the "Read" label -- deliveryTimestamp only shown
  // while Delivered is the current, non-superseded state.
  function stateTimestamp( recipient )
  {
    if( recipient.state === 3 )
      return recipient.readTimestamp;
    if( recipient.state === 2 )
      return recipient.deliveryTimestamp;
    return undefined;
  }

  Component.onCompleted: message_info_screen.refresh()

  Connections
  {
    target: chatMessageListModel
    function onDataChanged() { message_info_screen.refresh() }
    function onModelReset() { message_info_screen.refresh() }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Message info" )
      onBackRequested: message_info_screen.StackView.view.back()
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
        width: Math.min( parent.width - 32, message_info_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        // A simplified stand-in for the real bubble (MessageBubble.qml
        // itself is a ListView delegate, bound to that view's own `model`
        // context -- not reusable standalone here) with the same
        // own/received alignment, fill, border and pointed corner, just
        // enough to recognizably match "the message as it looks in chat".
        // bubble_rect's own width is a plain property binding off
        // message_text.implicitWidth (Text's own natural, pre-wrap width),
        // not a ColumnLayout Layout.preferredWidth -- the same approach as
        // MessageBubble.qml's own bubble_rect, since routing the same
        // implicitWidth-driven sizing through the Layout system's own width
        // assignment instead (Layout.preferredWidth referencing
        // message_text.implicitWidth, with message_text itself
        // anchors.fill'd back to this Rectangle) measurably overflowed the
        // bubble bounds instead of clamping to maxBubbleWidth.
        // **implicitHeight, not height**: a ColumnLayout sizes a child from
        // its implicitHeight, which a bare Item leaves at 0 -- with `height`
        // the layout gave the mock no room, the sections below were laid
        // over its text, and the Flickable's contentHeight
        // (content_column.implicitHeight) left it out, so the page could not
        // scroll to it.
        Item
        {
          id: bubble_wrapper
          Layout.fillWidth: true
          implicitHeight: bubble_rect.height

          readonly property bool isOwn: message_info_screen.fields.isOwnMessage === true
          readonly property real maxBubbleWidth: bubble_wrapper.width * 0.85

          Rectangle
          {
            id: bubble_rect
            radius: theme.bubbleRadius
            bottomRightRadius: bubble_wrapper.isOwn ? 4 : theme.bubbleRadius
            bottomLeftRadius: bubble_wrapper.isOwn ? theme.bubbleRadius : 4
            width: Math.min( message_text.implicitWidth + 22, bubble_wrapper.maxBubbleWidth )
            height: message_text.implicitHeight + 16
            color: bubble_wrapper.isOwn ? theme.bubbleOwnColor : theme.bubbleReceivedColor
            border.color: theme.bubbleBorderColor
            border.width: bubble_wrapper.isOwn ? 0 : 1
            anchors.top: parent.top
            anchors.left: bubble_wrapper.isOwn ? undefined : parent.left
            anchors.right: bubble_wrapper.isOwn ? parent.right : undefined

            PlainText
            {
              id: message_text
              anchors.fill: parent
              anchors.leftMargin: 12
              anchors.rightMargin: 10
              anchors.topMargin: 8
              anchors.bottomMargin: 8
              text: message_info_screen.fields.hasAttachment
                ? ( message_info_screen.fields.attachmentFileName || "" )
                : ( message_info_screen.fields.text || "" )
              // A code reads in the fixed font, as its block does.
              font.family: message_info_screen.fields.isCode === true ? themeController.fixedFontFamily : Qt.application.font.family
              wrapMode: Text.Wrap
              color: theme.textPrimaryColor
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          InfoRow
          {
            label: qsTr( "Created" )
            value: message_info_screen.fields.createdTimestamp
              ? DateTimeFormat.formatSmartTimestamp( message_info_screen.fields.createdTimestamp ) : ""
          }

          // Its sender's latest edit, on this device's clock: information only, the message keeps its place and time.
          InfoRow
          {
            visible: !!message_info_screen.fields.editedTimestamp
            label: qsTr( "Edited" )
            value: message_info_screen.fields.editedTimestamp
              ? DateTimeFormat.formatSmartTimestamp( message_info_screen.fields.editedTimestamp ) : ""
          }

          // Its sender deleted it for everyone: when, on this device's clock -- the placeholder keeps the creation's place and time.
          InfoRow
          {
            visible: !!message_info_screen.fields.deletedTimestamp
            label: qsTr( "Deleted" )
            value: message_info_screen.fields.deletedTimestamp
              ? DateTimeFormat.formatSmartTimestamp( message_info_screen.fields.deletedTimestamp ) : ""
          }
        }

        // Who reacted with what, newest first
        // (ChatMessageListModel::messageInfo()'s own "reactions").
        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Reactions" )
          visible: ( message_info_screen.fields.reactions || [] ).length > 0

          Repeater
          {
            model: message_info_screen.fields.reactions || []

            delegate: MemberRow
            {
              userId: modelData.reactorId
              displayName: modelData.isOwn ? qsTr( "You" ) : ( modelData.displayName || "" )
              colorHex: modelData.colorHex || ""
              subtitle: modelData.timestamp ? DateTimeFormat.formatSmartTimestamp( modelData.timestamp ) : ""

              trailing: PlainText
              {
                text: modelData.emoji
                font.pixelSize: 22
              }
            }
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true
          title: qsTr( "Recipients" )
          visible: message_info_screen.fields.isOwnMessage === true

          SettingsRow
          {
            visible: ( message_info_screen.fields.recipients || [] ).length === 0
            title: qsTr( "No recipients yet." )
          }

          // The room of whoever is online now: how many have it out of how
          // many it was sent to, above the list that names them.
          SettingsRow
          {
            visible: message_info_screen.fields.isDefaultChat === true && ( message_info_screen.fields.recipientCount || 0 ) > 0
            title: qsTr( "Delivered to %1 of %2" ).arg( message_info_screen.fields.deliveredCount || 0 )
                                                   .arg( message_info_screen.fields.recipientCount || 0 )
          }

          Repeater
          {
            model: message_info_screen.fields.recipients || []

            delegate: MemberRow
            {
              readonly property var stateDateTime: message_info_screen.stateTimestamp( modelData )
              readonly property bool isRead: modelData.state === 3
              readonly property bool isDelivered: modelData.state >= 2 && modelData.state !== 4

              userId: modelData.recipientId
              displayName: modelData.displayName || ""
              colorHex: modelData.colorHex || ""
              subtitle: stateDateTime
                ? qsTr( "%1 · %2" ).arg( message_info_screen.stateLabel( modelData.state ) )
                    .arg( DateTimeFormat.formatSmartTimestamp( stateDateTime ) )
                : message_info_screen.stateLabel( modelData.state )

              // Not delivered has a shape of its own, not only a missing tick.
              trailing: Icon
              {
                name: modelData.state === 4 ? "alert" : isDelivered ? "check-double" : "check"
                size: 18
                color: modelData.state === 4 ? theme.dangerColor : isRead ? theme.accentColor : theme.textSecondaryColor
              }
            }
          }
        }
      }
    }
  }
}
