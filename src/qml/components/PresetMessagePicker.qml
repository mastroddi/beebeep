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
// After QtQuick.Controls, so that SearchField is ours, SearchField.qml of
// this folder, and not the Controls' own of Qt 6.10.
import "."

// The composer's preset messages, right above the field, opened from the
// "+" menu (ComposerActionsMenu.qml): a filter, the presets in the user's
// own order, and the way to manage them. **A tap on a row sends it** as a
// message of its own; the trailing icon inserts it in the composer
// instead, to edit it first. While the composer holds an edit or a reply
// (insertsOnTap) a tap inserts, and the icon, which would do the same, is
// not shown. The caller decides what a send and an insert do, through
// sendRequested() and insertRequested().
//
// **Deliberately an item in the composer's column, not a Popup**, for
// MentionPicker.qml's reason: it moves with the screen and pushes the
// conversation up instead of covering it. **Unlike the "@" list it has a
// focus of its own**, its filter, which holds the keys: Up/Down move the
// current row, Return sends it, Shift+Return inserts it (the composer's
// own meaning of the two: Shift+Return never sends), Escape closes. The
// rows take no Tab stop -- two hundred presets would be four hundred --
// and a screen reader presses them as list items.
Rectangle
{
  id: preset_picker

  /** PresetMessageListModel.matching()'s rows for the filter: `presetId`, `name`, `text`, `label`, `preview`. */
  property var presets: []
  property int currentIndex: 0
  /** Shows which row Return picks: on a desktop, where a keyboard does. */
  property bool showsCurrent: true
  /** The filter takes the focus on open: on a desktop; on a phone the keyboard would cover the list. */
  property bool focusesFilter: true
  /** A tap inserts instead of sending: the composer holds an edit or a reply. */
  property bool insertsOnTap: false

  readonly property int padding: 6
  /** The height a row with a name and a line of text takes: the list shows four and a half. */
  readonly property int rowHeight: theme.touchTargetSize + 12
  /** Whether the list shows: open() and close(), as a Popup's. */
  readonly property bool opened: preset_picker.visible
  /** The user has no preset message yet. */
  readonly property bool isEmpty: presetMessageListModel.count === 0

  signal sendRequested( var presetId )
  signal insertRequested( string text )
  signal manageRequested()
  signal closed()

  /** @brief Shows the list, the filter holding filter_text (empty for every preset). */
  function open( filter_text )
  {
    filter_field.text = filter_text || ""
    preset_picker.refresh()
    if( !preset_picker.visible )
    {
      preset_picker.visible = true
      preset_picker.announceCount()
    }
    if( preset_picker.focusesFilter && !preset_picker.isEmpty )
      filter_field.forceActiveFocus()
  }

  function close()
  {
    if( !preset_picker.visible )
      return
    preset_picker.visible = false
    preset_picker.closed()
  }

  /** @brief The rows read again: the filter or the list changed. */
  function refresh()
  {
    preset_picker.presets = presetMessageListModel.matching( filter_field.text )
  }

  function moveUp()
  {
    if( preset_picker.presets.length > 0 )
      preset_picker.currentIndex = ( preset_picker.currentIndex + preset_picker.presets.length - 1 ) % preset_picker.presets.length
  }

  function moveDown()
  {
    if( preset_picker.presets.length > 0 )
      preset_picker.currentIndex = ( preset_picker.currentIndex + 1 ) % preset_picker.presets.length
  }

  /** @brief Sends preset, or inserts it when asked or when a tap inserts here. */
  function pick( preset, insert )
  {
    if( insert || preset_picker.insertsOnTap )
      preset_picker.insertRequested( preset.text )
    else
      preset_picker.sendRequested( preset.presetId )
  }

  function pickCurrent( insert )
  {
    if( preset_picker.currentIndex >= 0 && preset_picker.currentIndex < preset_picker.presets.length )
      preset_picker.pick( preset_picker.presets[ preset_picker.currentIndex ], insert )
  }

  // How many rows the list offers, said once it opens and as the filter narrows it.
  function announceCount()
  {
    preset_list.Accessible.announce( preset_picker.isEmpty ? empty_label.text
                                                           : qsTr( "%n preset message(s)", "", preset_picker.presets.length ), Accessible.Polite )
  }

  onPresetsChanged:
  {
    preset_picker.currentIndex = 0
    preset_list.positionViewAtBeginning()
  }

  Connections
  {
    target: presetMessageListModel
    function onPresetMessagesChanged()
    {
      if( preset_picker.opened )
        preset_picker.refresh()
    }
  }

  // Escape closes it wherever its focus is: the filter, Close, the last line.
  Keys.onEscapePressed: preset_picker.close()

  visible: false
  implicitHeight: picker_column.implicitHeight + 2 * preset_picker.padding
  radius: theme.cardRadius
  color: theme.surfaceColor
  border.color: theme.dividerColor
  border.width: 1

  ColumnLayout
  {
    id: picker_column
    anchors.fill: parent
    anchors.margins: preset_picker.padding
    spacing: 4

    RowLayout
    {
      Layout.fillWidth: true
      spacing: 4

      SearchField
      {
        id: filter_field
        objectName: "presetMessageFilter"
        Layout.fillWidth: true
        visible: !preset_picker.isEmpty
        placeholderText: qsTr( "Filter preset messages" )
        Accessible.name: placeholderText
        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoFullscreen
        onTextChanged:
        {
          preset_picker.refresh()
          if( preset_picker.opened )
            preset_picker.announceCount()
        }
        Keys.onUpPressed: preset_picker.moveUp()
        Keys.onDownPressed: preset_picker.moveDown()
        Keys.onReturnPressed: ( event ) => preset_picker.pickCurrent( event.modifiers & Qt.ShiftModifier )
        Keys.onEnterPressed: ( event ) => preset_picker.pickCurrent( event.modifiers & Qt.ShiftModifier )
      }

      Label
      {
        id: empty_label
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.leftMargin: 6
        visible: preset_picker.isEmpty
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        text: qsTr( "No preset messages yet" )
        color: theme.textSecondaryColor
      }

      IconButton
      {
        objectName: "presetMessagePickerClose"
        name: "close"
        subtle: true
        text: qsTr( "Close" )
        onClicked: preset_picker.close()
      }
    }

    ListView
    {
      id: preset_list
      objectName: "presetMessageList"
      Layout.fillWidth: true
      Layout.preferredHeight: Math.min( preset_list.contentHeight, preset_picker.rowHeight * 4.5 )
      visible: preset_picker.presets.length > 0
      clip: true
      boundsBehavior: Flickable.StopAtBounds
      model: preset_picker.presets
      currentIndex: preset_picker.currentIndex
      onCurrentIndexChanged: preset_list.positionViewAtIndex( preset_list.currentIndex, ListView.Contain )
      Accessible.role: Accessible.List
      Accessible.name: qsTr( "Preset messages" )

      delegate: AbstractButton
      {
        id: preset_row

        required property var modelData
        required property int index
        readonly property bool isCurrent: preset_picker.showsCurrent && index === preset_picker.currentIndex
        readonly property bool hasName: modelData.name.length > 0

        objectName: "presetMessageRow"
        width: ListView.view.width
        implicitHeight: Math.max( theme.touchTargetSize, row_layout.implicitHeight + 12 )
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        text: modelData.label
        Accessible.role: Accessible.ListItem
        Accessible.name: modelData.label
        Accessible.description: preset_picker.insertsOnTap ? qsTr( "Inserts it in the message" )
                                                           : ( preset_row.hasName ? modelData.preview : "" )
        Accessible.selected: preset_row.isCurrent
        Accessible.onPressAction: preset_picker.pick( preset_row.modelData, false )
        onClicked: preset_picker.pick( preset_row.modelData, false )

        background: Rectangle
        {
          radius: theme.chipRadius
          color: preset_row.isCurrent || preset_row.hovered || preset_row.pressed ? theme.accentSoftColor : "transparent"
          // The row Return picks: a ring in the accent colour, so it is
          // told by its shape too, not by its tint alone.
          border.width: preset_row.isCurrent ? 2 : 0
          border.color: theme.accentColor
        }

        contentItem: RowLayout
        {
          id: row_layout
          spacing: 4

          ColumnLayout
          {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            spacing: 1

            PlainLabel
            {
              Layout.fillWidth: true
              horizontalAlignment: Text.AlignLeft
              text: preset_row.modelData.label
              elide: Text.ElideRight
              maximumLineCount: 1
              font.weight: preset_row.hasName ? Font.DemiBold : Font.Normal
              color: theme.textPrimaryColor
            }

            PlainLabel
            {
              Layout.fillWidth: true
              horizontalAlignment: Text.AlignLeft
              visible: preset_row.hasName && preset_row.modelData.preview.length > 0
              text: preset_row.modelData.preview
              elide: Text.ElideRight
              maximumLineCount: 1
              font.pointSize: theme.fontSizeCaption
              color: theme.textSecondaryColor
            }
          }

          // Inserts the text in the composer, to change it before sending.
          // **Deliberately not a subtle IconButton**: a subtle one takes a
          // Tab stop, and the rows take none.
          IconButton
          {
            objectName: "presetMessageInsertButton"
            visible: !preset_picker.insertsOnTap
            name: "edit"
            color: theme.textSecondaryColor
            focusPolicy: Qt.NoFocus
            text: qsTr( "Edit before sending" )
            onClicked: preset_picker.pick( preset_row.modelData, true )
          }
        }
      }
    }

    Label
    {
      textFormat: Text.PlainText
      Layout.fillWidth: true
      Layout.leftMargin: 6
      Layout.topMargin: 6
      Layout.bottomMargin: 6
      visible: !preset_picker.isEmpty && preset_picker.presets.length === 0
      horizontalAlignment: Text.AlignLeft
      wrapMode: Text.WordWrap
      text: qsTr( "No preset message matches" )
      color: theme.textSecondaryColor
    }

    // The way to the management screen: "Add one" while there is none,
    // the list's last line otherwise.
    ActionButton
    {
      objectName: "presetMessageManageButton"
      Layout.alignment: Qt.AlignLeft
      focusPolicy: Qt.TabFocus
      iconName: preset_picker.isEmpty ? "plus" : "settings"
      text: preset_picker.isEmpty ? qsTr( "Add one" ) : qsTr( "Manage preset messages…" )
      onClicked: preset_picker.manageRequested()
    }
  }
}
