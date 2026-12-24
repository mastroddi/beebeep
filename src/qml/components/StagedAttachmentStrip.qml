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
import "LocalPicture.js" as LocalPicture

// The strip above the composer that holds what Send will send besides the
// text: a picture taken with "Screenshot", the photos and videos picked
// from the gallery, a pasted picture, the files dropped, pasted or chosen
// with "Send a file" -- generic, which is why it is a strip and not a sheet
// with its own Send. Each one shows its picture (a video its first frame,
// marked with a play sign) or, for a file that is no picture, a file's card
// with its type, and its name, with a remove button; nothing leaves until Send.
// ConversationScreen holds the list (stagedFiles) and acts on the signal.
Rectangle
{
  id: staged_strip

  /** What waits: {path, name, url, thumbnailPath, thumbnailUrl, video, picture, held} each -- url the file's, made from the path for every platform; thumbnailPath a video's picture, empty otherwise; picture false for a file the strip cannot draw; held a screenshot in memory, drawn from its url. */
  property var files: []

  /** One line, in a page too low for the pictures (LowRoom.qml): each a small picture, its name and its remove button, and how many when more than one. */
  property bool compact: false
  readonly property int fullHeight: files.length > 0 ? 96 + 16 : 0
  readonly property int compactHeight: files.length > 0 ? 36 + 6 : 0

  signal removeRequested( int index )

  implicitHeight: compact ? compactHeight : fullHeight
  visible: files.length > 0
  color: theme.surfaceColor
  Accessible.role: Accessible.List
  Accessible.name: qsTr( "Attachments to send" )

  Rectangle
  {
    anchors.top: parent.top
    width: parent.width
    height: 1
    color: theme.dividerColor
  }

  // How many wait: in one line the others are easily out of sight.
  PlainLabel
  {
    id: count_label
    objectName: "stagedAttachmentCount"
    visible: staged_strip.compact && staged_strip.files.length > 1
    anchors.left: parent.left
    anchors.leftMargin: 12
    anchors.verticalCenter: parent.verticalCenter
    text: staged_strip.files.length
    font.bold: true
    color: theme.textPrimaryColor
    Accessible.ignored: true // the list says it
  }

  ListView
  {
    id: strip_view
    objectName: "stagedAttachmentList"
    anchors.left: count_label.visible ? count_label.right : parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 8
    anchors.rightMargin: 8
    height: staged_strip.compact ? 36 : 96
    orientation: ListView.Horizontal
    spacing: 8
    clip: true
    model: staged_strip.files

    delegate: Rectangle
    {
      id: staged_item
      required property var modelData
      required property int index
      width: staged_strip.compact ? 190 : 150
      height: strip_view.height
      radius: theme.cardRadius
      color: theme.dialogColor
      border.width: 1
      border.color: theme.dividerColor
      Accessible.role: Accessible.ListItem
      Accessible.name: modelData.video === true ? qsTr( "Video %1" ).arg( modelData.name ) : modelData.name

      readonly property bool isPicture: staged_item.modelData.picture !== false

      Image
      {
        id: thumbnail
        objectName: "stagedAttachmentPicture"
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 4
        width: staged_strip.compact ? height : parent.width - 8
        height: staged_strip.compact ? parent.height - 8 : parent.height - name_label.height - 12
        visible: staged_item.isPicture
        // A file that is no picture is never read as one; a file of this device only through the picture reader.
        source: !staged_item.isPicture ? ""
          : staged_item.modelData.held === true ? staged_item.modelData.url
          : LocalPicture.urlFor( staged_item.modelData.thumbnailPath || staged_item.modelData.path )
        sourceSize.width: 300
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        Accessible.ignored: true
      }

      // A file that is no picture: its card, the file's icon and its type -- never a broken picture.
      Column
      {
        objectName: "stagedAttachmentFileCard"
        visible: !staged_item.isPicture
        anchors.centerIn: thumbnail
        spacing: 4

        Icon
        {
          anchors.horizontalCenter: parent.horizontalCenter
          name: "file"
          size: staged_strip.compact ? 20 : 32
          color: theme.textSecondaryColor
          Accessible.ignored: true
        }

        PlainLabel
        {
          anchors.horizontalCenter: parent.horizontalCenter
          readonly property int dot: staged_item.modelData.name.lastIndexOf( "." )
          // fits: an extension of a few letters, cut at eight
          text: dot > 0 ? staged_item.modelData.name.substring( dot + 1, dot + 9 ).toUpperCase() : ""
          visible: text.length > 0 && !staged_strip.compact // the name says it
          font.pointSize: theme.fontSizeCaption
          font.bold: true
          color: theme.textSecondaryColor
          Accessible.ignored: true
        }
      }

      // A video: the play sign over its picture, so it never reads as a
      // photo. Media chrome, not theme, as in the chat's own video preview.
      Rectangle
      {
        objectName: "stagedAttachmentVideoMark"
        visible: staged_item.modelData.video === true
        anchors.centerIn: thumbnail
        width: staged_strip.compact ? 18 : 32
        height: width
        radius: width / 2
        color: Qt.alpha( "#000000", 0.55 )

        Icon
        {
          anchors.centerIn: parent
          name: "play"
          size: staged_strip.compact ? 12 : 18
          color: "#FFFFFF"
          Accessible.ignored: true
        }
      }

      PlainLabel
      {
        id: name_label
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: staged_strip.compact ? thumbnail.width + 10 : 4
        anchors.rightMargin: staged_strip.compact ? 34 : 4 // the remove button
        anchors.bottomMargin: staged_strip.compact ? Math.round( ( parent.height - height ) / 2 ) : 4
        text: staged_item.modelData.name
        elide: Text.ElideMiddle
        horizontalAlignment: staged_strip.compact ? Text.AlignLeft : Text.AlignHCenter
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        Accessible.ignored: true
      }

      IconButton
      {
        objectName: "stagedAttachmentRemove"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: staged_strip.compact ? 2 : 0
        width: 32
        height: 32
        name: "close"
        color: theme.textPrimaryColor
        text: qsTr( "Remove %1" ).arg( staged_item.modelData.name )
        onClicked: staged_strip.removeRequested( staged_item.index )
      }
    }
  }
}
