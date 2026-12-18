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

// The preset messages, managed: the list in the user's own order -- the
// order the composer's picker shows -- with Add and Sort by name in the
// header. Reached from Settings > Preferences and from the picker's last
// line. A row opens its edit screen (PresetMessageEditScreen.qml); its
// menu (the trailing icon, a long press, a right click, the Menu key) holds
// Edit, Move up, Move down and Delete.
//
// **Two ways to reorder**: the handle at the row's leading edge drags it
// (by touch or mouse), a line in the accent colour showing where it will
// land; Move up / Move down in the row's menu are the keyboard's and the
// screen reader's way, and the long way down a long list. **Sort by name
// is an action, never a mode**: it rewrites the user's order once, after
// a confirmation, and a preset added later goes at the end.
Item
{
  id: presets_screen
  objectName: "presetMessagesScreen"

  /** The row being dragged by its handle, and the row it would land on; -1 while none. */
  property int dragFrom: -1
  property int dragTo: -1
  /** The preset the open row menu or the deletion's question is about. */
  property var menuPresetId: 0
  property int menuIndex: -1
  property string menuLabel

  // States a picture or a test reaches without tapping (gui_show's
  // properties): the edit screen of a new preset or of the one with that
  // label, a row's menu, Sort by name's question.
  property bool addAsked: false
  onAddAskedChanged: if( presets_screen.addAsked ) { presets_screen.addAsked = false; presets_screen.openEditor( 0 ) }
  property string editAsked
  onEditAskedChanged:
  {
    const row = presets_screen.rowOfLabel( presets_screen.editAsked )
    presets_screen.editAsked = ""
    if( row >= 0 )
      presets_screen.openEditor( presets_screen.presetIdAt( row ) )
  }
  property string rowMenuAsked
  onRowMenuAskedChanged: if( presets_screen.rowMenuAsked.length > 0 ) menu_timer.restart()
  property bool sortAsked: false
  onSortAskedChanged: menu_timer.restart()
  // A menu or a dialog opened while the page slides in stays where the slide began: after it.
  Timer
  {
    id: menu_timer
    interval: 400
    onTriggered:
    {
      if( presets_screen.sortAsked )
      {
        presets_screen.sortAsked = false
        sort_dialog.open()
      }
      if( presets_screen.rowMenuAsked.length === 0 )
        return
      const row = presets_screen.rowOfLabel( presets_screen.rowMenuAsked )
      presets_screen.rowMenuAsked = ""
      const item = row >= 0 ? preset_list.itemAtIndex( row ) : null
      if( item )
        presets_screen.openRowMenu( item, item.width - 24, item.height / 2, row )
    }
  }

  function presetIdAt( row )
  {
    return presetMessageListModel.presetAt( row ).presetId
  }

  function rowOfLabel( label )
  {
    for( let row = 0; row < presetMessageListModel.count; ++row )
    {
      if( presetMessageListModel.presetAt( row ).label === label )
        return row
    }
    return -1
  }

  function openEditor( preset_id )
  {
    presets_screen.StackView.view.push( Qt.resolvedUrl( "PresetMessageEditScreen.qml" ), { presetId: preset_id } )
  }

  /** The row's menu at x, y inside item: only the moves the row can make. */
  function openRowMenu( item, x, y, row )
  {
    presets_screen.menuIndex = row
    const preset = presetMessageListModel.presetAt( row )
    presets_screen.menuPresetId = preset.presetId
    presets_screen.menuLabel = preset.label
    const menu_entries = [ { action: "edit", text: qsTr( "Edit" ), icon: "edit" } ]
    if( row > 0 )
      menu_entries.push( { action: "up", text: qsTr( "Move up" ), icon: "arrow-up" } )
    if( row < presetMessageListModel.count - 1 )
      menu_entries.push( { action: "down", text: qsTr( "Move down" ), icon: "arrow-down" } )
    menu_entries.push( { action: "delete", text: qsTr( "Delete" ), icon: "trash", destructive: true } )
    row_menu.entries = menu_entries
    row_menu.popupAt( item, x, y )
  }

  /** The row a dragged row's centre is over, in the list's content: the first or the last past the ends. */
  function rowAt( content_y )
  {
    const row = preset_list.indexAt( 1, content_y )
    if( row >= 0 )
      return row
    return content_y < 0 ? 0 : presetMessageListModel.count - 1
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "Preset messages" )
      onBackRequested: presets_screen.StackView.view.back()
      actions: [
        IconButton
        {
          objectName: "presetMessagesAddButton"
          name: "plus"
          //: A button: the verb.
          text: qsTr( "Add" )
          enabled: !presetMessageListModel.full
          opacity: enabled ? 1 : 0.4
          onClicked: presets_screen.openEditor( 0 )
        },
        IconButton
        {
          id: header_more_button
          objectName: "presetMessagesMoreButton"
          name: "more"
          text: qsTr( "More" )
          Accessible.role: Accessible.ButtonMenu
          enabled: presetMessageListModel.count > 1
          opacity: enabled ? 1 : 0.4
          onClicked: header_menu.popupAt( header_more_button, 0, header_more_button.height )
        }
      ]
    }

    ColumnLayout
    {
      id: content_column
      // At most its stack's readable width, centred: the card does not stretch across a wide window.
      Layout.maximumWidth: presets_screen.StackView.view?.readableWidth ?? presets_screen.width
      Layout.fillWidth: true
      Layout.fillHeight: true
      Layout.alignment: Qt.AlignHCenter
      Layout.margins: 16
      Layout.leftMargin: theme.pageMargin
      Layout.rightMargin: theme.pageMargin
      spacing: 12

      Label
      {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: presetMessageListModel.count > 0
        wrapMode: Text.WordWrap
        color: theme.textSecondaryColor
        text: qsTr( "The \"+\" beside the message field offers them in this order. Drag a row by its handle to move it." )
      }

      // The cap reached: said, not only shown by a greyed Add.
      PlainLabel
      {
        objectName: "presetMessagesFullLabel"
        Layout.fillWidth: true
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        visible: presetMessageListModel.full
        wrapMode: Text.WordWrap
        color: theme.warningTextColor
        text: qsTr( "You have %1 preset messages, the most there can be: delete one to add another." ).arg( presetMessageListModel.maxCount )
        Accessible.role: Accessible.StaticText
        Accessible.name: text
      }

      // None yet: what they are, and the way to the first; it scrolls where the text is larger than the page.
      Flickable
      {
        id: none_yet_view
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: presetMessageListModel.count === 0
        contentWidth: width
        contentHeight: none_yet_column.implicitHeight + 24
        interactive: contentHeight > height
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout
        {
          id: none_yet_column
          y: 24
          width: none_yet_view.width
          spacing: 12

          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font.bold: true
            color: theme.textPrimaryColor
            text: qsTr( "No preset messages yet" )
          }

          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: theme.textSecondaryColor
            text: qsTr( "Write a text once, then send it again with a tap from the \"+\" beside the message field." )
          }

          ActionButton
          {
            objectName: "presetMessagesFirstAddButton"
            wide: true
            kind: "filled"
            Layout.fillWidth: true
            //: A button: the verb.
            text: qsTr( "Add" )
            iconName: "plus"
            onClicked: presets_screen.openEditor( 0 )
          }
        }
      }

      Item
      {
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: presetMessageListModel.count > 0

        Rectangle
        {
          width: parent.width
          height: Math.min( preset_list.contentHeight + 2, parent.height )
          visible: presetMessageListModel.count > 0
          radius: theme.cardRadius
          color: theme.surfaceColor
          border.width: 1
          border.color: theme.dividerColor
          clip: true

          ListView
          {
            id: preset_list
            objectName: "presetMessagesList"
            anchors.fill: parent
            anchors.margins: 1
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: presets_screen.dragFrom < 0
            model: presetMessageListModel
            Accessible.role: Accessible.List
            Accessible.name: qsTr( "Preset messages" )

            moveDisplaced: Transition { NumberAnimation { properties: "y"; duration: 150 } }
            move: Transition { NumberAnimation { properties: "y"; duration: 150 } }

            // Where the dragged row will land: above the row it is over when
            // it goes up, below it when it goes down.
            Rectangle
            {
              parent: preset_list.contentItem
              z: 3
              visible: presets_screen.dragFrom >= 0 && presets_screen.dragTo >= 0 && presets_screen.dragTo !== presets_screen.dragFrom
              readonly property Item target: visible ? preset_list.itemAtIndex( presets_screen.dragTo ) : null
              x: 8
              width: preset_list.width - 16
              height: 2
              radius: 1
              color: theme.accentColor
              y: target ? ( presets_screen.dragTo < presets_screen.dragFrom ? target.y - 1 : target.y + target.height - 1 ) : 0
            }

            delegate: Item
            {
              id: preset_row

              required property int index
              required property var presetId
              required property string name
              required property string label
              required property string preview

              objectName: "presetMessagesRow"
              width: ListView.view.width
              height: row_body.implicitHeight
              z: drag_handler.active ? 2 : 0

              Rectangle
              {
                id: row_body
                width: parent.width
                implicitHeight: Math.max( theme.touchTargetSize + 8, row_layout.implicitHeight + 16 )
                color: drag_handler.active ? theme.accentSoftColor
                     : row_button.pressed || row_button.hovered ? Qt.alpha( theme.accentSoftColor, 0.6 ) : theme.surfaceColor
                border.width: drag_handler.active || row_button.visualFocus ? 2 : 0
                border.color: theme.accentColor
                radius: drag_handler.active || row_button.visualFocus ? theme.chipRadius : 0

                RowLayout
                {
                  id: row_layout
                  anchors.fill: parent
                  anchors.rightMargin: 4
                  spacing: 0

                  // The handle: a press and a drag move the row. Silent for a
                  // screen reader, which moves it with the menu's Move up/down.
                  Item
                  {
                    objectName: "presetMessagesRowHandle"
                    Layout.preferredWidth: theme.touchTargetSize
                    Layout.fillHeight: true
                    Accessible.ignored: true

                    Icon
                    {
                      anchors.centerIn: parent
                      name: "grip"
                      size: 20
                      color: theme.textSecondaryColor
                    }

                    HoverHandler
                    {
                      cursorShape: drag_handler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    }

                    DragHandler
                    {
                      id: drag_handler
                      target: row_body
                      xAxis.enabled: false
                      grabPermissions: PointerHandler.CanTakeOverFromAnything
                      onActiveChanged:
                      {
                        if( active )
                        {
                          presets_screen.dragFrom = preset_row.index
                          presets_screen.dragTo = preset_row.index
                          return
                        }
                        const from = presets_screen.dragFrom
                        const to = presets_screen.dragTo
                        const preset_id = preset_row.presetId
                        presets_screen.dragFrom = -1
                        presets_screen.dragTo = -1
                        row_body.y = 0
                        if( from >= 0 && to >= 0 && to !== from )
                          presetMessageListModel.move( preset_id, to )
                      }
                    }

                    Connections
                    {
                      target: row_body
                      enabled: drag_handler.active
                      function onYChanged() { presets_screen.dragTo = presets_screen.rowAt( preset_row.y + row_body.y + row_body.height / 2 ) }
                    }
                  }

                  // The row itself: a tap edits it; a long press, a right
                  // click or the Menu key opens its menu.
                  AbstractButton
                  {
                    id: row_button
                    objectName: "presetMessagesRowButton"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    text: preset_row.label
                    Accessible.role: Accessible.ListItem
                    Accessible.name: preset_row.label
                    Accessible.description: preset_row.name.length > 0 ? preset_row.preview : ""
                    Accessible.onPressAction: presets_screen.openEditor( preset_row.presetId )
                    onClicked: presets_screen.openEditor( preset_row.presetId )
                    onPressAndHold: presets_screen.openRowMenu( row_button, row_button.width / 2, row_button.height / 2, preset_row.index )
                    Keys.onPressed: ( event ) =>
                    {
                      if( event.key === Qt.Key_Menu || ( event.key === Qt.Key_F10 && ( event.modifiers & Qt.ShiftModifier ) ) )
                      {
                        presets_screen.openRowMenu( row_button, row_button.width / 2, row_button.height / 2, preset_row.index )
                        event.accepted = true
                      }
                    }

                    TapHandler
                    {
                      acceptedButtons: Qt.RightButton
                      // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
                      // event, so a finger's tap would open it too (a touch has the long press).
                      acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                      onTapped: ( point ) => presets_screen.openRowMenu( row_button, point.position.x, point.position.y, preset_row.index )
                    }

                    background: null
                    // The name over the text's first line, the two together in the row's middle.
                    contentItem: Item
                    {
                      implicitHeight: row_labels.implicitHeight

                      ColumnLayout
                      {
                        id: row_labels
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 1

                        PlainLabel
                        {
                          Layout.fillWidth: true
                          horizontalAlignment: Text.AlignLeft
                          text: preset_row.label
                          elide: Text.ElideRight
                          maximumLineCount: 1
                          font.weight: preset_row.name.length > 0 ? Font.DemiBold : Font.Normal
                          color: theme.textPrimaryColor
                        }

                        PlainLabel
                        {
                          Layout.fillWidth: true
                          horizontalAlignment: Text.AlignLeft
                          visible: preset_row.name.length > 0 && preset_row.preview.length > 0
                          text: preset_row.preview
                          elide: Text.ElideRight
                          maximumLineCount: 1
                          font.pointSize: theme.fontSizeCaption
                          color: theme.textSecondaryColor
                        }
                      }
                    }
                  }

                  IconButton
                  {
                    id: row_more_button
                    objectName: "presetMessagesRowMenuButton"
                    name: "more"
                    color: theme.textSecondaryColor
                    text: qsTr( "More options" )
                    Accessible.role: Accessible.ButtonMenu
                    onClicked: presets_screen.openRowMenu( row_more_button, 0, row_more_button.height, preset_row.index )
                  }
                }

                Rectangle
                {
                  visible: preset_row.index < presetMessageListModel.count - 1 && !drag_handler.active
                  height: 1
                  anchors.left: parent.left
                  anchors.right: parent.right
                  anchors.bottom: parent.bottom
                  anchors.leftMargin: theme.touchTargetSize
                  color: theme.dividerColor
                }
              }
            }
          }
        }
      }
    }
  }

  ContextMenu
  {
    id: row_menu
    objectName: "presetMessagesRowMenu"
    onTriggered: ( action ) =>
    {
      if( action === "edit" )
        presets_screen.openEditor( presets_screen.menuPresetId )
      else if( action === "up" )
        presetMessageListModel.move( presets_screen.menuPresetId, presets_screen.menuIndex - 1 )
      else if( action === "down" )
        presetMessageListModel.move( presets_screen.menuPresetId, presets_screen.menuIndex + 1 )
      else if( action === "delete" )
        delete_dialog.open()
    }
  }

  ContextMenu
  {
    id: header_menu
    objectName: "presetMessagesHeaderMenu"
    entries: [ { action: "sort", text: qsTr( "Sort by name" ), icon: "sort" } ]
    onTriggered: ( action ) => { if( action === "sort" ) sort_dialog.open() }
  }

  ConfirmDialog
  {
    id: delete_dialog
    objectName: "presetMessageDeleteDialog"
    anchors.centerIn: parent
    width: Math.min( presets_screen.width * 0.9, 320 )
    heading: qsTr( "Delete preset message" )
    actions: ConfirmAction
    {
      text: qsTr( "Delete" )
      accessibleName: qsTr( "Delete the preset message" )
      destructive: true
      onTriggered: presetMessageListModel.remove( presets_screen.menuPresetId )
    }

    PlainLabel
    {
      width: delete_dialog.availableWidth
      wrapMode: Text.WordWrap
      //: %1 is the preset message's name, or its text's first line.
      text: qsTr( "\"%1\" will be deleted." ).arg( presets_screen.menuLabel )
    }
  }

  ConfirmDialog
  {
    id: sort_dialog
    objectName: "presetMessagesSortDialog"
    anchors.centerIn: parent
    width: Math.min( presets_screen.width * 0.9, 320 )
    heading: qsTr( "Sort by name" )
    actions: ConfirmAction
    {
      text: qsTr( "Sort" )
      accessibleName: qsTr( "Sort the preset messages by name" )
      onTriggered: presetMessageListModel.sortByName()
    }

    Label
    {
      textFormat: Text.PlainText
      width: sort_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: qsTr( "The preset messages are put in alphabetical order: the order you gave them is replaced. A preset added later goes at the end." )
    }
  }
}
