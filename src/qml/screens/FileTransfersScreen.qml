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

// Pushed by ChatsScreen.qml's header transfer icon -- app-wide, not
// scoped to whichever chat is open (a transfer may belong to any chat,
// whether or not it's currently open), backed by the single Main.cpp-owned
// fileTransferListModel context property. Deliberately no row-to-chat
// navigation -- see FileTransferListModel's own class comment. One row
// per transfer: a direction tile (arrow up = sending, down = receiving),
// the file name, "peer · state · size", a progress bar while bytes move,
// and the actions that apply to the row's own state.
Item
{
  id: file_transfers_screen
  objectName: "fileTransfersScreen" // the Apps list lights its row while it is open beside it

  // A state a picture or a test reaches without tapping (gui_show's properties): the question asked on Cancel, for
  // the row of the file so named.
  property string cancelAsked
  onCancelAskedChanged: if( file_transfers_screen.cancelAsked.length > 0 ) cancel_asked_timer.restart()
  // A dialog opened while the page slides in stays where the slide began: after it.
  Timer
  {
    id: cancel_asked_timer
    interval: 400
    onTriggered:
    {
      for( let i = 0; i < file_transfer_list_view.count; ++i )
      {
        const row = file_transfer_list_view.itemAtIndex( i )
        if( row && row.fileName === file_transfers_screen.cancelAsked )
        {
          cancel_transfer_dialog.ask( row.fileName, row.messageId, row.peerUuid )
          break
        }
      }
      file_transfers_screen.cancelAsked = ""
    }
  }

  function stateLabel( state )
  {
    switch( state )
    {
    case 1: return qsTr( "Offered" );
    case 2: return qsTr( "Accepted" );
    case 3: return qsTr( "Requesting" );
    case 4: return qsTr( "Transferring" );
    case 5: return qsTr( "Paused" );
    default: return "";
    }
  }

  function formatFileSize( bytes )
  {
    if( bytes < 1024 )
      return qsTr( "%1 B" ).arg( bytes );
    if( bytes < 1024 * 1024 )
      return qsTr( "%1 KB" ).arg( ( bytes / 1024 ).toFixed( 1 ) );
    if( bytes < 1024 * 1024 * 1024 )
      return qsTr( "%1 MB" ).arg( ( bytes / ( 1024 * 1024 ) ).toFixed( 1 ) );
    return qsTr( "%1 GB" ).arg( ( bytes / ( 1024 * 1024 * 1024 ) ).toFixed( 1 ) );
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "File transfers" )
      onBackRequested: file_transfers_screen.StackView.view.back()
    }

    ListView
    {
      id: file_transfer_list_view
      Layout.fillWidth: true
      Layout.maximumWidth: file_transfers_screen.StackView.view?.readableWidth ?? Number.POSITIVE_INFINITY // centred, as every page's cards
      Layout.alignment: Qt.AlignHCenter
      Layout.fillHeight: true
      clip: true
      model: fileTransferListModel

      delegate: Item
      {
        id: transfer_row

        readonly property bool isReceive: model.direction === 1 // FileTransferRecord::Direction -- Send = 0, Receive = 1
        readonly property bool isMoving: model.state === 3 || model.state === 4 // Requesting / Transferring
        // The row's key and name, for the question cancelAsked opens.
        readonly property string fileName: model.fileName
        readonly property var messageId: model.messageId
        readonly property var peerUuid: model.peerUuid

        width: ListView.view.width
        implicitHeight: row_layout.implicitHeight + 24

        Rectangle
        {
          anchors.fill: parent
          color: theme.surfaceColor

          Rectangle
          {
            height: 1
            anchors.left: parent.left
            anchors.leftMargin: theme.pageMargin + 40 + 12
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            color: theme.dividerColor
          }
        }

        RowLayout
        {
          id: row_layout
          anchors.left: parent.left
          anchors.right: parent.right
          anchors.verticalCenter: parent.verticalCenter
          anchors.leftMargin: theme.pageMargin
          anchors.rightMargin: theme.pageMargin
          spacing: 12

          Rectangle
          {
            Layout.preferredWidth: 40
            Layout.preferredHeight: 40
            Layout.alignment: Qt.AlignTop
            radius: theme.iconTileRadius
            color: theme.accentSoftColor

            Icon
            {
              anchors.centerIn: parent
              name: transfer_row.isReceive ? "arrow-down" : "arrow-up"
              size: 22
              color: theme.accentColor
            }
          }

          ColumnLayout
          {
            Layout.fillWidth: true
            spacing: 4

            PlainLabel
            {
              Layout.fillWidth: true
              text: model.fileName
              elide: Text.ElideMiddle
              font.weight: Font.DemiBold
              color: theme.textPrimaryColor
            }

            PlainLabel
            {
              Layout.fillWidth: true
              objectName: "transferStateText"
              //: %1 is the person at the other end who paused this transfer.
              text: model.heldByOther ? qsTr( "Paused by %1" ).arg( model.peerDisplayName ) : model.peerDisplayName + " · " + file_transfers_screen.stateLabel( model.state )
                + " · " + file_transfers_screen.formatFileSize( model.fileSize )
              elide: Text.ElideRight
              font.pointSize: theme.fontSizeCaption
              color: theme.textSecondaryColor
            }

            ProgressBar
            {
              Layout.fillWidth: true
              visible: transfer_row.isMoving
              from: 0
              to: 1
              value: model.fileSize > 0 ? model.bytesTransferred / model.fileSize : 0
            }

            Flow
            {
              Layout.fillWidth: true
              Layout.topMargin: 4
              spacing: 8

              ActionButton
              {
                objectName: "transferAcceptButton"
                visible: model.state === 1 && transfer_row.isReceive // Offered, Receive
                kind: "filled"
                iconName: "check"
                text: qsTr( "Accept" )
                onClicked: fileTransferController.acceptFileTransfer( model.messageId )
              }
              ActionButton
              {
                objectName: "transferRejectButton"
                visible: model.state === 1 && transfer_row.isReceive
                iconName: "close"
                text: qsTr( "Reject" )
                onClicked: fileTransferController.rejectFileTransfer( model.messageId )
              }
              ActionButton
              {
                objectName: "transferPauseButton"
                visible: transfer_row.isMoving
                iconName: "pause"
                text: qsTr( "Pause" )
                onClicked: fileTransferController.pauseFileTransfer( model.messageId, model.peerUuid )
              }
              ActionButton
              {
                objectName: "transferResumeButton"
                visible: model.state === 5 && !model.heldByOther // theirs to resume: a button here would do nothing
                iconName: "play"
                text: qsTr( "Resume" )
                onClicked: fileTransferController.resumeFileTransfer( model.messageId, model.peerUuid )
              }
              ActionButton
              {
                // Also our own offer the peer has not decided on (Offered, Send): withdrawn per recipient.
                objectName: "transferCancelButton"
                visible: transfer_row.isMoving || model.state === 5 || ( model.state === 1 && !transfer_row.isReceive )
                iconName: "close"
                text: qsTr( "Cancel" )
                onClicked: cancel_transfer_dialog.ask( model.fileName, model.messageId, model.peerUuid )
              }
            }
          }
        }
      }

      ColumnLayout
      {
        anchors.centerIn: parent
        width: parent.width * 0.8
        visible: file_transfer_list_view.count === 0
        spacing: 10

        Icon
        {
          Layout.alignment: Qt.AlignHCenter
          name: "transfer"
          size: 40
          color: theme.textDisabledColor
        }

        Label
        {
          textFormat: Text.PlainText
          Layout.fillWidth: true
          horizontalAlignment: Text.AlignHCenter
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "No active file transfers." )
        }
      }
    }
  }

  // A transfer cancelled cannot be resumed: asked first, for the row it was asked on.
  CancelTransferDialog
  {
    id: cancel_transfer_dialog

    property var messageId
    property var peerUuid

    function ask( file_name, message_id, peer_uuid )
    {
      fileName = file_name
      messageId = message_id
      peerUuid = peer_uuid
      open()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min( file_transfers_screen.width * 0.9, 320 )
    onCancelConfirmed: fileTransferController.cancelFileTransfer( messageId, peerUuid )
  }
}
