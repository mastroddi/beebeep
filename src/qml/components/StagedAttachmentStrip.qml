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

  signal removeRequested( int index )

  implicitHeight: files.length > 0 ? strip_view.height + 16 : 0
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

  ListView
  {
    id: strip_view
    objectName: "stagedAttachmentList"
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 8
    anchors.rightMargin: 8
    height: 96
    orientation: ListView.Horizontal
    spacing: 8
    clip: true
    model: staged_strip.files

    delegate: Rectangle
    {
      id: staged_item
      required property var modelData
      required property int index
      width: 150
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
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 4
        height: parent.height - name_label.height - 12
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
          size: 32
          color: theme.textSecondaryColor
          Accessible.ignored: true
        }

        PlainLabel
        {
          anchors.horizontalCenter: parent.horizontalCenter
          readonly property int dot: staged_item.modelData.name.lastIndexOf( "." )
          // fits: an extension of a few letters, cut at eight
          text: dot > 0 ? staged_item.modelData.name.substring( dot + 1, dot + 9 ).toUpperCase() : ""
          visible: text.length > 0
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
        width: 32
        height: 32
        radius: width / 2
        color: Qt.alpha( "#000000", 0.55 )

        Icon
        {
          anchors.centerIn: parent
          name: "play"
          size: 18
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
        anchors.margins: 4
        text: staged_item.modelData.name
        elide: Text.ElideMiddle
        horizontalAlignment: Text.AlignHCenter
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
        Accessible.ignored: true
      }

      IconButton
      {
        objectName: "stagedAttachmentRemove"
        anchors.top: parent.top
        anchors.right: parent.right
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
