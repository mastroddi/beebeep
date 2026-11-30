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

// An album's tiles in its first message's bubble, as WhatsApp lays them out
// by count: 2 side by side; 3 one tall tile and two squares beside it; 4 a
// 2 x 2 grid; 5 or more the first four as a 2 x 2 grid, the fourth under a
// dark scrim with "+N" -- the photos not seen, the fourth among them.
// Presentational: what a tile does is the bubble's (tileActivated,
// tileHeld, showAllRequested), since a tile is another message.
Item
{
  id: album_grid

  /** ChatMessageListModel's albumItems: the first four members' tile data. */
  property var items: []
  /** How many photos and videos the album holds. */
  property int albumSize: 0
  /** ChatMessageListModel::albumCountText(): "6 photos and 1 video". */
  property string countText
  /** The sender and the time, said after the album's name. */
  property string senderAndTime
  /** The widest the grid may be: the bubble's room. */
  property real maxWidth: 300

  /** A tile tapped, or Enter on it: index into items. */
  signal tileActivated( int index )
  /** A tile held: its message's own menu, anchored on the tile. */
  signal tileHeld( int index, Item tile )
  /** The "+N" tile: every photo, on the album screen. */
  signal showAllRequested()

  readonly property int gap: 2
  readonly property real gridWidth: Math.min( 300, maxWidth )
  readonly property real cell: ( gridWidth - gap ) / 2
  readonly property int hiddenCount: albumSize > 4 ? albumSize - 3 : 0
  // **Deliberately not a theme colour**: it darkens a photo, not the theme.
  // **Deliberately 0.5**: "+N" is large text, white on it reaches 3:1 even
  // over a white photo (3.95:1; 0.4 gave 2.85:1).
  readonly property color moreScrimColor: Qt.rgba( 0, 0, 0, 0.5 )

  /** Read by the bubble's width, as its other blocks' naturalWidth. */
  readonly property real naturalWidth: gridWidth
  implicitWidth: gridWidth
  implicitHeight: albumSize === 2 ? cell : gridWidth

  // FileTransferState's values, as MessageBubble.qml mirrors them.
  readonly property int transferStateOffered: 1
  readonly property int transferStateRequesting: 3
  readonly property int transferStateTransferring: 4
  readonly property int transferStatePaused: 5

  /** Where tile index sits, by count: x, y, width, height. */
  function tileRect( index )
  {
    if( albumSize === 2 )
      return Qt.rect( index * ( cell + gap ), 0, cell, cell )
    if( albumSize === 3 )
      return index === 0 ? Qt.rect( 0, 0, cell, gridWidth )
                         : Qt.rect( cell + gap, ( index - 1 ) * ( cell + gap ), cell, cell )
    return Qt.rect( ( index % 2 ) * ( cell + gap ), Math.floor( index / 2 ) * ( cell + gap ), cell, cell )
  }

  //: A photo album in a chat, read by a screen reader: "Album, 6 photos and 1 video", then who sent it and when.
  Accessible.role: Accessible.Grouping
  //: %1 is a phrase like '6 photos and 1 video'.
  Accessible.name: qsTr( "Album, %1" ).arg( album_grid.countText ) + ( album_grid.senderAndTime.length > 0 ? ", " + album_grid.senderAndTime : "" )

  Repeater
  {
    model: album_grid.items

    Rectangle
    {
      id: tile
      objectName: "albumTile"

      required property var modelData
      required property int index
      readonly property rect place: album_grid.tileRect( index )
      readonly property bool isVideo: !!modelData.isVideo
      readonly property bool showsMore: album_grid.hiddenCount > 0 && index === 3
      readonly property bool waitsForAcceptance: !modelData.isOwn && modelData.transferState === album_grid.transferStateOffered
      readonly property bool transfers: modelData.transferState === album_grid.transferStateRequesting
                                        || modelData.transferState === album_grid.transferStateTransferring
                                        || modelData.transferState === album_grid.transferStatePaused

      x: place.x
      y: place.y
      width: place.width
      height: place.height
      radius: theme.chipRadius - 2
      clip: true
      // Media chrome: an empty tile is dark in both themes, as the video placeholder.
      color: "#000000"

      activeFocusOnTab: true
      Accessible.role: Accessible.Button
      //: An album's last tile, read by a screen reader: "Show all 6 photos and 1 video".
      Accessible.name: tile.showsMore ? qsTr( "Show all %1" ).arg( album_grid.countText )
                                       //: One video of an album, read by a screen reader; %1 is its file name.
                                       : tile.isVideo ? qsTr( "Video %1" ).arg( modelData.fileName || "" )
                                                      //: One photo of an album, read by a screen reader; %1 is its file name.
                                                      : qsTr( "Picture: %1" ).arg( modelData.fileName || "" )
      Accessible.onPressAction: tile.activate()
      Keys.onSpacePressed: tile.activate()
      Keys.onReturnPressed: tile.activate()
      Keys.onEnterPressed: tile.activate()

      function activate()
      {
        if( tile.showsMore )
          album_grid.showAllRequested()
        else
          album_grid.tileActivated( tile.index )
      }

      Image
      {
        anchors.fill: parent
        visible: !!tile.modelData.thumbnailUrl
        source: tile.modelData.thumbnailUrl || ""
        fillMode: Image.PreserveAspectCrop
        Accessible.ignored: true
      }

      Icon
      {
        anchors.centerIn: parent
        visible: tile.isVideo && !tile.showsMore && !tile.waitsForAcceptance
        name: "play"
        size: 32
        color: "#FFFFFF"
        Accessible.ignored: true
      }

      // Not accepted yet: the download glyph; a tap accepts this one.
      Icon
      {
        anchors.centerIn: parent
        visible: tile.waitsForAcceptance && !tile.showsMore
        name: "arrow-down"
        size: 32
        color: "#FFFFFF"
        Accessible.ignored: true
      }

      // Its own progress, along the bottom.
      Rectangle
      {
        visible: tile.transfers
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        height: 4
        width: parent.width * ( tile.modelData.totalBytes > 0 ? tile.modelData.bytesTransferred / tile.modelData.totalBytes : 0 )
        color: theme.accentColor
        Accessible.ignored: true
      }

      Rectangle
      {
        anchors.fill: parent
        visible: tile.showsMore
        color: album_grid.moreScrimColor
        Accessible.ignored: true

        PlainText
        {
          objectName: "albumMoreText"
          anchors.centerIn: parent
          text: "+" + album_grid.hiddenCount
          // Over a darkened photo in both themes: white, large.
          color: "#FFFFFF"
          font.pointSize: theme.fontSizeBody * 2
          font.bold: true
          // fits: "+" and at most a few digits in half the grid's width.
          Accessible.ignored: true
        }
      }

      // Selected for a batch action: a check over the tile.
      Rectangle
      {
        visible: tile.modelData.isSelected === true
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 6
        width: 22
        height: 22
        radius: 11
        color: theme.accentColor
        Accessible.ignored: true

        Icon
        {
          anchors.centerIn: parent
          name: "check"
          size: 14
          color: "#FFFFFF"
        }
      }

      Rectangle
      {
        objectName: "focusRing"
        anchors.fill: parent
        visible: tile.activeFocus
        color: "transparent"
        radius: tile.radius
        border.width: 2
        border.color: theme.accentColor
        Accessible.ignored: true
      }

      MouseArea
      {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: tile.activate()
        onPressAndHold: album_grid.tileHeld( tile.index, tile )
      }
    }
  }
}
