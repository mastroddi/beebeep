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
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"
import "../components/DateTimeFormat.js" as DateTimeFormat

// Every photo and video of an album, in the order picked, each a tap to
// open it -- an album's "+N" pushes it. Its header as WhatsApp's: the
// sender centred ("You" for the local user), the count by kind under it.
Item
{
  id: album_screen
  objectName: "albumScreen"

  /** ChatMessageListModel's albumId: the album's first message. */
  property var albumId: undefined
  property var items: []
  property string countText
  // **Deliberately darker than the grid's "+N" scrim**: a photo's time is
  // small text, and white on it must reach 4.5:1 over any photo, a white
  // one too (5.7:1 at 0.6; 0.4 gave 2.85:1). Not a theme colour: it darkens
  // a photo, the same in both themes.
  readonly property color footerScrimColor: Qt.rgba( 0, 0, 0, 0.6 )
  // An album of one, a screenshot this side sent with no file: shown from
  // the vault, saved from there with "Save as...".
  readonly property bool isLoneVaultPicture: album_screen.items.length === 1 && !!album_screen.items[ 0 ].vaultImageUrl
  // FileTransferState's values, as MessageBubble.qml mirrors them.
  readonly property int transferStateOffered: 1
  readonly property int transferStateRequesting: 3
  readonly property int transferStateTransferring: 4
  readonly property int transferStatePaused: 5

  /** Shows message at the foot for a moment and says it to a screen reader. */
  function showNotice( message )
  {
    notice_label.text = message
    notice_timer.restart()
    album_screen.Accessible.announce( message, Accessible.Polite )
  }

  function refresh()
  {
    if( !album_screen.albumId )
      return
    // **Deliberately kept where it was**: a new list rebuilds the view at its
    // top, and a photo tapped far down would leave sight as its download starts.
    const first_shown = album_list.indexAt( 0, album_list.contentY )
    const first_item = first_shown >= 0 ? album_list.itemAtIndex( first_shown ) : null
    const into_first = first_item ? album_list.contentY - first_item.y : 0
    album_screen.items = chatMessageListModel.albumAllItems( album_screen.albumId )
    album_screen.countText = chatMessageListModel.albumCountText( album_screen.albumId )
    if( first_shown > 0 || into_first > 0 )
    {
      album_list.positionViewAtIndex( first_shown, ListView.Beginning )
      album_list.contentY += into_first
    }
  }

  function localFileUrl( local_path )
  {
    const normalized = local_path.replace( /\\/g, "/" )
    return normalized.startsWith( "/" ) ? "file://" + normalized : "file:///" + normalized
  }

  Component.onCompleted: album_screen.refresh()
  onAlbumIdChanged: album_screen.refresh()

  Connections
  {
    target: chatMessageListModel
    function onDataChanged() { album_screen.refresh() }
    function onRowsRemoved() { album_screen.refresh() }
    function onVaultAttachmentSaved( message_uuid, ok )
    {
      if( !album_screen.isLoneVaultPicture || String( message_uuid ) !== String( album_screen.items[ 0 ].messageUuid ) )
        return
      // The code screen's own words, borrowed by their context: no new entry for the translators.
      album_screen.showNotice( ok ? qsTranslate( "CodeViewerScreen", "Saved." ) : qsTranslate( "CodeViewerScreen", "The file could not be written." ) )
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      objectName: "albumScreenHeader"
      Layout.fillWidth: true
      centered: true
      title: album_screen.items.length === 0 ? "" : album_screen.items[ 0 ].isOwn ? qsTr( "You" ) : ( album_screen.items[ 0 ].senderName || "" )
      subtitle: album_screen.countText
      onBackRequested: album_screen.StackView.view.back()

      actions: [
        IconButton
        {
          objectName: "albumScreenSaveButton"
          visible: album_screen.isLoneVaultPicture
          name: "export"
          // The code screen's own words, borrowed by their context: no new entry for the translators.
          text: qsTranslate( "CodeViewerScreen", "Save as..." )
          onClicked:
          {
            save_dialog.selectedFile = save_dialog.currentFolder + "/" + ( album_screen.items[ 0 ].fileName || "" )
            save_dialog.open()
          }
        }
      ]
    }

    ListView
    {
      id: album_list
      objectName: "albumScreenList"
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      spacing: 4
      model: album_screen.items

      delegate: Rectangle
      {
        id: album_item
        objectName: "albumScreenItem"

        required property var modelData
        readonly property bool isVideo: !!modelData.isVideo
        // Not accepted yet: a tap accepts it, as its tile in the chat does --
        // the photos behind the chat's "+N" have no other way in.
        readonly property bool waitsForAcceptance: !modelData.isOwn && modelData.transferState === album_screen.transferStateOffered
        readonly property bool transfers: modelData.transferState === album_screen.transferStateRequesting
                                          || modelData.transferState === album_screen.transferStateTransferring
                                          || modelData.transferState === album_screen.transferStatePaused

        width: ListView.view.width
        height: Math.max( theme.touchTargetSize, thumbnail.status === Image.Ready && thumbnail.implicitWidth > 0
                          ? width * thumbnail.implicitHeight / thumbnail.implicitWidth : width * 0.75 )
        // Media chrome: dark behind a photo in both themes.
        color: "#000000"

        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        //: One video of an album, read by a screen reader; %1 is its file name.
        Accessible.name: album_item.isVideo ? qsTr( "Video %1" ).arg( modelData.fileName || "" )
                                            //: One photo of an album, read by a screen reader; %1 is its file name.
                                            : qsTr( "Picture: %1" ).arg( modelData.fileName || "" )
        // Its time, read after its name; where it stands is in the message's info, as for a bubble.
        Accessible.description: DateTimeFormat.timeOfDay( modelData.timestamp )
        Accessible.onPressAction: album_item.open()
        Keys.onSpacePressed: album_item.open()
        Keys.onReturnPressed: album_item.open()
        Keys.onEnterPressed: album_item.open()

        function open()
        {
          if( album_item.waitsForAcceptance )
            fileTransferController.acceptFileTransfer( album_item.modelData.messageUuid )
          else if( !!album_item.modelData.openPath )
            attachmentOpener.openFile( album_item.modelData.openPath, album_item.modelData.senderName || "" )
        }

        Image
        {
          id: thumbnail
          anchors.fill: parent
          visible: !!album_item.modelData.vaultImageUrl || !!album_item.modelData.thumbnailUrl
          // A screenshot with no file whole from the vault, at the screen's width; else its thumbnail.
          source: album_item.modelData.vaultImageUrl || album_item.modelData.thumbnailUrl || ""
          sourceSize.width: !!album_item.modelData.vaultImageUrl ? Math.ceil( album_item.width * Screen.devicePixelRatio ) : 0
          fillMode: Image.PreserveAspectFit
          Accessible.ignored: true
        }

        Icon
        {
          anchors.centerIn: parent
          visible: album_item.isVideo && !album_item.waitsForAcceptance
          name: "play"
          size: 48
          color: "#FFFFFF"
          Accessible.ignored: true
        }

        // Not accepted yet: the download glyph; a tap accepts this one.
        Icon
        {
          objectName: "albumScreenItemDownload"
          anchors.centerIn: parent
          visible: album_item.waitsForAcceptance
          name: "arrow-down"
          size: 48
          color: "#FFFFFF"
          Accessible.ignored: true
        }

        // Its own progress, along the bottom.
        Rectangle
        {
          objectName: "albumScreenItemProgress"
          visible: album_item.transfers
          anchors.left: parent.left
          anchors.bottom: parent.bottom
          height: 4
          width: parent.width * ( album_item.modelData.totalBytes > 0 ? album_item.modelData.bytesTransferred / album_item.modelData.totalBytes : 0 )
          color: theme.accentColor
          Accessible.ignored: true
        }

        // Its time, and on one's own its ticks, at its bottom-right as a
        // bubble's footer (WhatsApp's album): on a small scrim of its own,
        // legible on any photo. The "!" is a mark
        // alone here: the album's own "!" in the chat says who did not get it.
        Rectangle
        {
          objectName: "albumScreenItemFooter"
          anchors.right: parent.right
          anchors.bottom: parent.bottom
          anchors.margins: 6
          width: photo_time_ticks.implicitWidth + 8
          height: photo_time_ticks.implicitHeight + 8
          radius: 6
          color: album_screen.footerScrimColor
          Accessible.ignored: true

          MessageTimeTicks
          {
            id: photo_time_ticks
            anchors.centerIn: parent
            timestamp: album_item.modelData.timestamp
            isOwn: !!album_item.modelData.isOwn
            deliveryState: album_item.modelData.deliveryState || 0
            onImage: true
            notDeliveredActionable: false
          }
        }

        Rectangle
        {
          objectName: "focusRing"
          anchors.fill: parent
          visible: album_item.activeFocus
          color: "transparent"
          border.width: 2
          border.color: theme.accentColor
          Accessible.ignored: true
        }

        MouseArea
        {
          anchors.fill: parent
          cursorShape: Qt.PointingHandCursor
          onClicked: album_item.open()
        }
      }
    }

    Label
    {
      id: notice_label
      objectName: "albumScreenNotice"
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.margins: 12
      visible: notice_timer.running
      horizontalAlignment: Text.AlignHCenter
      color: theme.textSecondaryColor
      Accessible.role: Accessible.StaticText
      Accessible.name: text

      Timer
      {
        id: notice_timer
        interval: 2500
      }
    }
  }

  FileDialog
  {
    id: save_dialog
    fileMode: FileDialog.SaveFile
    onAccepted: chatMessageListModel.saveVaultAttachment( album_screen.items[ 0 ].messageUuid, save_dialog.selectedFile )
  }
}
