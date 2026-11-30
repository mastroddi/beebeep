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

// "Screenshot" in the composer's "+" when there is a choice: which screen,
// or which other program's window, each a tile with its thumbnail
// (screenshotSources, ScreenshotSourceModel). A tile is the choice -- no
// second button to confirm: the dialog closes and the picture is taken.
// The screens' thumbnails are there when it opens, the windows' arrive one
// at a time; a tile can be chosen before its thumbnail. Closing it, by a
// choice or not, forgets the thumbnails. Over the whole window, not the
// conversation's pane: the tiles need the room. The caller opens it after
// screenshotSources.refresh() and handles the two signals.
CardDialog
{
  id: screenshot_source_dialog

  signal screenChosen( int screen_index )
  signal windowChosen( string window_id )

  function choose( kind, source_id )
  {
    screenshot_source_dialog.close()
    if( kind === "screen" )
      screenshot_source_dialog.screenChosen( parseInt( source_id ) )
    else
      screenshot_source_dialog.windowChosen( source_id )
  }

  /** The tile titled title chosen as a click would; false when there is none. */
  function chooseTitled( title )
  {
    const source = screenshotSources.sourceTitled( title )
    if( !source.kind )
      return false
    screenshot_source_dialog.choose( source.kind, source.sourceId )
    return true
  }

  parent: Overlay.overlay
  anchors.centerIn: parent
  width: Math.min( parent ? parent.width - 32 : 640, 640 )
  height: Math.min( parent ? parent.height - 32 : 560, implicitHeight ) // as tall as the tiles, then it scrolls
  //: The title of the dialog that asks what a screenshot is taken of.
  heading: qsTr( "Take a screenshot" )
  onClosed: screenshotSources.clear()

  // **Our own margin inside the card, the same on every style**: a style's is meant for its own frame
  // -- Fusion's 6 put the words against our rounded edge, iOS's is 16 and 23 -- so the title, the content and the
  // buttons sit 16 from the card's sides, the buttons 16 from its bottom. The title is the style's own Label (a header
  // of our own made Fusion report a binding loop): its margins are set once it exists, never as a grouped binding.
  padding: 16
  topPadding: 8
  Component.onCompleted:
  {
    if( !header )
      return
    header.leftPadding = 16
    header.rightPadding = 16
    header.topPadding = 16
    header.bottomPadding = 0
  }

  // One tile: the thumbnail (or the source's icon until it comes), the
  // name, a line under it. The whole tile is the button.
  component SourceTile: AbstractButton
  {
    id: source_tile

    required property string kind
    required property string sourceId
    required property string title
    required property string detail
    required property bool current
    required property string thumbnail

    readonly property string caption: source_tile.current
      //: Under the screen BeeBEEP's window is on, in the Screenshot dialog; %1 its size in pixels.
      ? ( source_tile.detail.length > 0 ? qsTr( "%1, BeeBEEP is here" ).arg( source_tile.detail ) : qsTr( "BeeBEEP is here" ) )
      : source_tile.detail

    width: 184
    height: 168
    padding: 8
    text: source_tile.title
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    Accessible.role: Accessible.Button
    Accessible.name: source_tile.title
    Accessible.description: source_tile.caption
    Accessible.onPressAction: source_tile.clicked()
    Keys.onReturnPressed: source_tile.clicked()
    Keys.onEnterPressed: source_tile.clicked()
    onClicked: screenshot_source_dialog.choose( source_tile.kind, source_tile.sourceId )

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle
    {
      radius: theme.chipRadius
      color: source_tile.down ? theme.accentSoftColor : source_tile.hovered ? theme.surfaceColor : "transparent"
      // The dialog's own edge colour: a divider's is lost on the dark dialog.
      border.color: source_tile.hovered ? theme.accentColor : theme.dialogBorderColor
      border.width: 1

      // The keyboard's focus (a tap never gives it), in the accent colour.
      Rectangle
      {
        objectName: "focusRing"
        visible: source_tile.visualFocus
        anchors.fill: parent
        anchors.margins: 2
        radius: theme.chipRadius
        color: "transparent"
        border.width: 2
        border.color: theme.accentColor
      }
    }

    contentItem: ColumnLayout
    {
      spacing: 4

      Item
      {
        Layout.fillWidth: true
        Layout.preferredHeight: 104
        Accessible.ignored: true

        Image
        {
          anchors.fill: parent
          source: source_tile.thumbnail
          fillMode: Image.PreserveAspectFit
          smooth: true
          visible: source_tile.thumbnail.length > 0
        }

        Icon
        {
          anchors.centerIn: parent
          visible: source_tile.thumbnail.length === 0
          name: source_tile.kind === "screen" ? "monitor" : "app-window"
          size: 32
          color: theme.textSecondaryColor
        }
      }

      PlainLabel
      {
        Layout.fillWidth: true
        text: source_tile.title
        elide: Text.ElideRight
        maximumLineCount: 1
        horizontalAlignment: Text.AlignHCenter
        color: theme.textPrimaryColor
        Accessible.ignored: true
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: source_tile.caption.length > 0
        text: source_tile.caption
        elide: Text.ElideRight
        maximumLineCount: 1
        horizontalAlignment: Text.AlignHCenter
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        Accessible.ignored: true
      }
    }
  }

  ScrollView
  {
    id: source_scroll
    anchors.fill: parent
    contentWidth: availableWidth
    clip: true

    ColumnLayout
    {
      width: source_scroll.availableWidth
      spacing: 8

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        //: A heading in the Screenshot dialog, above the screens.
        text: qsTr( "Screens" )
        wrapMode: Text.Wrap
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.role: Accessible.Heading
        Accessible.name: text
      }

      Flow
      {
        Layout.fillWidth: true
        spacing: 8

        Repeater
        {
          model: screenshotSources
          delegate: SourceTile
          {
            objectName: "screenshotScreenTile"
            visible: kind === "screen"
          }
        }
      }

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.topMargin: 8
        visible: screenshotSources.windowCount > 0
        //: A heading in the Screenshot dialog, above the other programs' windows.
        text: qsTr( "Windows" )
        wrapMode: Text.Wrap
        font.weight: Font.DemiBold
        color: theme.textPrimaryColor
        Accessible.role: Accessible.Heading
        Accessible.name: text
      }

      Flow
      {
        Layout.fillWidth: true
        spacing: 8

        Repeater
        {
          model: screenshotSources
          delegate: SourceTile
          {
            objectName: "screenshotWindowTile"
            visible: kind === "window"
          }
        }
      }
    }
  }

  footer: DialogButtonBox
  {
    background: null
    // **Deliberately our own spacing**: iOS's button box joins its buttons -- its spacing is the width of the separator
    // its own background draws, which this replaces, and it has no padding -- so Yes and No touched there. The sides
    // and the bottom are the dialog's own margin.
    spacing: 6
    leftPadding: 16
    rightPadding: 16
    topPadding: 0
    bottomPadding: 16

    ActionButton
    {
      objectName: "screenshotSourceDialogCancel"
      text: qsTr( "Cancel" )
      DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
    }
  }
}
