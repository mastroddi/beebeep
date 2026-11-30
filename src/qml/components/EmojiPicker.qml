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

// The emoji picker: category tabs over a grid of real Unicode emoji from
// emojiController's catalog, plus the local user's recent picks. Stateless
// beyond the tab on screen -- the caller positions and parents it, and
// decides what a pick means through emojiPicked(): the desktop composer
// inserts at the caret and stays open (closeOnPick false, several emoji in
// a row), the reaction flow toggles a reaction and closes.
//
// **Deliberately one category at a time, not one long sectioned scroll**:
// a GridView has no sections, and ~1900 delegates in one flickable would
// make every tab jump a scroll-position computation instead of a model
// swap.
//
// **The Recent tab is a snapshot taken on open**: recording a pick moves
// it to the front of emojiController.recentEmojis, and a live binding
// would reshuffle the grid under the pointer while the composer keeps the
// picker open.
Popup
{
  id: emoji_picker

  /** Close after a pick (a reaction: one emoji is the whole job) or stay open (the composer: several in a row). */
  property bool closeOnPick: false

  /** "recent" or one of emojiController.categories' keys; kept across opens, so the picker reopens where it was left. */
  property string currentKey: ""

  property var recentSnapshot: []

  signal emojiPicked( string emoji )

  readonly property int cellSize: 40
  readonly property int columns: 8

  readonly property var tabs: [
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "recent", icon: "clock", title: qsTr( "Recent" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "smileys", icon: "smile", title: qsTr( "Smileys & emotion" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "people", icon: "hand", title: qsTr( "People & body" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "animals", icon: "leaf", title: qsTr( "Animals & nature" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "food", icon: "coffee", title: qsTr( "Food & drink" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "travel", icon: "car", title: qsTr( "Travel & places" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "activities", icon: "ball", title: qsTr( "Activities" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "objects", icon: "bulb", title: qsTr( "Objects" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "symbols", icon: "heart", title: qsTr( "Symbols" ) },
    //: An emoji category: use the name the emoji keyboard of that system shows in this language.
    { key: "flags", icon: "flag", title: qsTr( "Flags" ) }
  ]

  readonly property var currentEmojis:
  {
    if( emoji_picker.currentKey === "recent" )
      return emoji_picker.recentSnapshot
    const categories = emojiController.categories
    for( let i = 0; i < categories.length; ++i )
    {
      if( categories[ i ].key === emoji_picker.currentKey )
        return categories[ i ].emojis
    }
    return []
  }

  readonly property string currentTitle:
  {
    for( let i = 0; i < emoji_picker.tabs.length; ++i )
    {
      if( emoji_picker.tabs[ i ].key === emoji_picker.currentKey )
        return emoji_picker.tabs[ i ].title
    }
    return ""
  }

  padding: 8
  // Each side too: FluentWinUI3's Popup sets the four itself, which padding alone does not override.
  leftPadding: padding
  rightPadding: padding
  topPadding: padding
  bottomPadding: padding
  margins: 8
  width: Math.min( emoji_picker.columns * emoji_picker.cellSize + 2 * emoji_picker.padding + 8,
                   ( Overlay.overlay ? Overlay.overlay.width : 400 ) - 16 )
  height: 360

  onAboutToShow:
  {
    emoji_picker.recentSnapshot = emojiController.recentEmojis
    if( emoji_picker.currentKey === "" || ( emoji_picker.currentKey === "recent" && emoji_picker.recentSnapshot.length === 0 ) )
      emoji_picker.currentKey = emoji_picker.recentSnapshot.length > 0 ? "recent" : "smileys"
    emoji_grid.positionViewAtBeginning()
  }

  background: Rectangle
  {
    radius: theme.cardRadius
    color: theme.surfaceColor
    border.color: theme.dividerColor
    border.width: 1
  }

  contentItem: ColumnLayout
  {
    spacing: 4

    // A RowLayout sharing the width out, not a Row of computed widths: the
    // popup's own width settles only once Overlay.overlay is known, and a
    // Row's implicit width from the first pass would hold the whole
    // ColumnLayout wider than the popup.
    RowLayout
    {
      Layout.fillWidth: true
      spacing: 0

      Repeater
      {
        model: emoji_picker.tabs

        delegate: AbstractButton
        {
          id: tab_button

          required property var modelData
          readonly property bool isCurrent: modelData.key === emoji_picker.currentKey

          Layout.fillWidth: true
          Layout.preferredHeight: 36
          implicitWidth: 24
          hoverEnabled: true
          text: modelData.title
          focusPolicy: Qt.NoFocus

          ToolTip.visible: hovered
          ToolTip.delay: 600
          ToolTip.text: modelData.title // plain: the picker's own category titles

          contentItem: Item
          {
            Icon
            {
              anchors.centerIn: parent
              name: tab_button.modelData.icon
              size: 20
              color: tab_button.isCurrent ? theme.tabActiveColor : theme.tabInactiveColor
            }
          }

          background: Item
          {
            Rectangle
            {
              anchors.fill: parent
              anchors.margins: 2
              radius: theme.chipRadius - 2
              color: tab_button.hovered ? theme.accentSoftColor : "transparent"
            }

            Rectangle
            {
              visible: tab_button.isCurrent
              anchors.bottom: parent.bottom
              anchors.horizontalCenter: parent.horizontalCenter
              width: parent.width - 8
              height: 2
              radius: 1
              color: theme.tabActiveColor
            }
          }

          onClicked:
          {
            if( emoji_picker.currentKey === modelData.key )
              return
            emoji_picker.currentKey = modelData.key
            emoji_grid.positionViewAtBeginning()
          }
        }
      }
    }

    Rectangle
    {
      Layout.fillWidth: true
      Layout.preferredHeight: 1
      color: theme.dividerColor
    }

    PlainLabel
    {
      Layout.fillWidth: true
      Layout.leftMargin: 4
      text: emoji_picker.currentTitle
      color: theme.textSecondaryColor
      font.pointSize: theme.fontSizeCaption
      elide: Text.ElideRight
    }

    GridView
    {
      id: emoji_grid
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true
      cellWidth: Math.floor( width / Math.max( 1, Math.floor( width / emoji_picker.cellSize ) ) )
      cellHeight: emoji_picker.cellSize
      boundsBehavior: Flickable.StopAtBounds
      model: emoji_picker.currentEmojis

      ScrollBar.vertical: ScrollBar {}

      delegate: AbstractButton
      {
        id: emoji_button

        required property string modelData

        width: emoji_grid.cellWidth
        height: emoji_grid.cellHeight
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        text: modelData

        contentItem: PlainText
        {
          text: emoji_button.modelData
          font.pixelSize: 26
          horizontalAlignment: Text.AlignHCenter
          verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle
        {
          anchors.fill: parent
          anchors.margins: 2
          radius: theme.chipRadius - 2
          color: emoji_button.down ? theme.accentSoftColor
            : emoji_button.hovered ? Qt.alpha( theme.textPrimaryColor, 0.06 )
            : "transparent"
        }

        onClicked:
        {
          emojiController.recordRecentEmoji( modelData )
          emoji_picker.emojiPicked( modelData )
          if( emoji_picker.closeOnPick )
            emoji_picker.close()
        }
      }

      PlainLabel
      {
        anchors.centerIn: parent
        width: parent.width - 32
        visible: emoji_grid.count === 0
        text: emoji_picker.currentKey === "recent" ? qsTr( "The emoji you pick will show up here." ) : ""
        color: theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
      }
    }
  }
}
