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

// The composer's "@" list in a group: "@all" first, then the members whose
// name starts with what follows the "@", each with its avatar. The caret
// stays in the composer, which drives the list: Up/Down move the current
// row, Enter or Tab picks it, Escape closes (ConversationScreen.qml); a
// tap or a click picks a row. The caller places it and decides what a pick
// does through picked().
//
// **Deliberately no focus of its own**: typing goes on in the composer
// while the list narrows, as in every messenger; the current row is shown
// on a desktop only, where a keyboard picks it.
//
// **Deliberately an item in the composer's column, not a Popup**: a popup
// opened while its screen slides in stays where the slide began, out of
// the window; an item above the field moves with the screen and pushes
// the conversation up instead of covering it.
Rectangle
{
  id: mention_picker

  /** mentionCandidates()' rows: `userId`, `name`, `isEveryone`; set through offer(). */
  property var candidates: []
  property int currentIndex: 0
  /** What the rows answer, as offer() was told: the same again is a refresh, not a new search. */
  property string question: ""
  /** Shows which row Enter picks: on a desktop, where a keyboard does. */
  property bool showsCurrent: true
  /** The group whose people are offered: the "@all" row shows its picture, or its people glyph. */
  property var groupId: 0
  property var groupAvatarVersion: 0
  property string groupColorHex: ""

  readonly property int rowHeight: Math.max( theme.touchTargetSize, theme.avatarHeaderSize + 12 )
  readonly property int padding: 4
  /** Whether the list shows: open() and close(), as a Popup's. */
  readonly property bool opened: mention_picker.visible

  signal picked( var candidate )
  signal closed()

  function open()
  {
    if( mention_picker.visible )
      return
    mention_picker.visible = true
    mention_picker.announceCount()
  }

  function close()
  {
    if( !mention_picker.visible )
      return
    mention_picker.visible = false
    mention_picker.closed()
  }

  function moveUp()
  {
    if( mention_picker.candidates.length > 0 )
      mention_picker.currentIndex = ( mention_picker.currentIndex + mention_picker.candidates.length - 1 ) % mention_picker.candidates.length
  }

  function moveDown()
  {
    if( mention_picker.candidates.length > 0 )
      mention_picker.currentIndex = ( mention_picker.currentIndex + 1 ) % mention_picker.candidates.length
  }

  function pickCurrent()
  {
    if( mention_picker.currentIndex >= 0 && mention_picker.currentIndex < mention_picker.candidates.length )
      mention_picker.picked( mention_picker.candidates[ mention_picker.currentIndex ] )
  }

  // How many rows the list offers, said once it opens and as typing narrows it.
  function announceCount()
  {
    mention_list.Accessible.announce( qsTr( "%n suggestion(s)", "", mention_picker.candidates.length ), Accessible.Polite )
  }

  // One row is one person, or "@all".
  function isSameCandidate( row, other )
  {
    return row.isEveryone === other.isEveryone && ( row.isEveryone || row.userId === other.userId )
  }

  // Takes the rows for a question (the "@" and what follows it). The same
  // question again while open is a refresh -- the group published anew, a
  // member renamed -- and keeps the highlighted row on that person
  // wherever they now stand; a new question, or that person gone, starts
  // from the top. The count is said again only when it or the question
  // changed.
  function offer( rows, question )
  {
    const refresh = mention_picker.opened && question === mention_picker.question
    const highlighted = mention_picker.candidates[ mention_picker.currentIndex ]
    const kept = refresh && highlighted !== undefined ? rows.findIndex( row => mention_picker.isSameCandidate( row, highlighted ) ) : -1
    const count_changed = rows.length !== mention_picker.candidates.length
    mention_picker.question = question
    mention_picker.candidates = rows
    if( kept >= 0 )
    {
      mention_picker.currentIndex = kept
      mention_list.positionViewAtIndex( kept, ListView.Contain )
    }
    else
    {
      mention_picker.currentIndex = 0
      mention_list.positionViewAtBeginning()
    }
    if( mention_picker.opened && ( !refresh || count_changed ) )
      mention_picker.announceCount()
  }

  visible: false
  implicitHeight: Math.min( mention_list.contentHeight, mention_picker.rowHeight * 4.5 ) + 2 * mention_picker.padding
  radius: theme.cardRadius
  color: theme.surfaceColor
  border.color: theme.dividerColor
  border.width: 1

  ListView
  {
    id: mention_list
    objectName: "mentionList"
    anchors.fill: parent
    anchors.margins: mention_picker.padding
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    model: mention_picker.candidates
    currentIndex: mention_picker.currentIndex
    onCurrentIndexChanged: mention_list.positionViewAtIndex( mention_list.currentIndex, ListView.Contain )
    Accessible.role: Accessible.List
    Accessible.name: qsTr( "People to mention" )

    delegate: AbstractButton
    {
      id: mention_row

      required property var modelData
      required property int index
      readonly property bool isCurrent: mention_picker.showsCurrent && index === mention_picker.currentIndex
      readonly property var userFields: modelData.isEveryone ? ( {} ) : userListModel.userAsMap( modelData.userId )

      objectName: "mentionRow"
      width: ListView.view.width
      height: mention_picker.rowHeight
      hoverEnabled: true
      focusPolicy: Qt.NoFocus
      text: modelData.isEveryone ? "@" + modelData.name : modelData.name
      Accessible.role: Accessible.ListItem
      Accessible.name: modelData.isEveryone ? qsTr( "@%1, everyone in this group" ).arg( modelData.name ) : modelData.name
      Accessible.selected: mention_row.isCurrent
      Accessible.onPressAction: mention_picker.picked( mention_row.modelData )
      onClicked: mention_picker.picked( mention_row.modelData )

      background: Rectangle
      {
        radius: theme.chipRadius
        color: mention_row.isCurrent || mention_row.hovered || mention_row.pressed ? theme.accentSoftColor : "transparent"
        // The row Enter picks: a ring in the accent colour, so it is
        // told by its shape too, not by its tint alone.
        border.width: mention_row.isCurrent ? 2 : 0
        border.color: theme.accentColor
      }

      contentItem: RowLayout
      {
        spacing: 10

        AvatarImage
        {
          visible: !mention_row.modelData.isEveryone
          Layout.preferredWidth: theme.avatarHeaderSize
          Layout.preferredHeight: theme.avatarHeaderSize
          Layout.leftMargin: 6
          userId: mention_row.modelData.isEveryone ? 0 : mention_row.modelData.userId
          avatarVersion: mention_row.userFields.avatarVersion || 0
          displayName: mention_row.modelData.name
          colorHex: mention_row.userFields.colorHex || ""
        }

        // "@all" is the group: the group's own picture, its people glyph when it has none.
        AvatarImage
        {
          visible: mention_row.modelData.isEveryone
          Layout.preferredWidth: theme.avatarHeaderSize
          Layout.preferredHeight: theme.avatarHeaderSize
          Layout.leftMargin: 6
          userId: mention_picker.groupId
          avatarVersion: mention_picker.groupAvatarVersion
          isGroup: true
          displayName: mention_row.modelData.name
          colorHex: mention_picker.groupColorHex
        }

        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 1

          PlainLabel
          {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            text: mention_row.text
            elide: Text.ElideRight
            font.weight: Font.DemiBold
            color: theme.textPrimaryColor
          }

          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            visible: mention_row.modelData.isEveryone
            text: qsTr( "Everyone in this group" )
            elide: Text.ElideRight
            font.pointSize: theme.fontSizeCaption
            color: theme.textSecondaryColor
          }
        }
      }
    }
  }
}
