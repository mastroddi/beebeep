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

// One preset message written or changed, pushed from the list
// (PresetMessagesScreen.qml): an optional short name, the text exactly as
// it will be sent, Save; for one already kept, Delete under it. Also opened
// by a message's "Save as preset message", its text already written. The rules
// are said where the person types -- the name's under its field, the
// text's counter near the limit -- and Save stays disabled while the
// preset could not be kept. Back leaves without saving, as every form here.
Item
{
  id: edit_screen
  objectName: "presetMessageEditScreen"

  /** The preset changed; 0 for a new one. */
  property var presetId: 0
  readonly property bool isNew: !edit_screen.presetId
  /** What the two fields hold -- the console's gui_show types them for the screenshots. */
  property alias typedName: name_row.text
  property alias typedText: text_area.text
  /** A new one while as many are kept as can be: Save waits, the reason said. */
  readonly property bool listFull: edit_screen.isNew && presetMessageListModel.full
  readonly property bool canSave: presetMessageListModel.canSave( name_row.text, text_area.text ) && !edit_screen.listFull

  function save()
  {
    if( !edit_screen.canSave )
      return
    const saved = edit_screen.isNew ? presetMessageListModel.add( name_row.text, text_area.text )
                                    : presetMessageListModel.update( edit_screen.presetId, name_row.text, text_area.text )
    if( saved )
      edit_screen.StackView.view.back()
  }

  Component.onCompleted:
  {
    if( edit_screen.isNew )
      return
    const preset = presetMessageListModel.preset( edit_screen.presetId )
    name_row.text = preset.name || ""
    text_area.text = preset.text || ""
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: edit_screen.isNew ? qsTr( "New preset message" ) : qsTr( "Edit preset message" )
      onBackRequested: edit_screen.StackView.view.back()
    }

    Flickable
    {
      id: flickable
      objectName: "presetMessageEditFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 32
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, edit_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 16
        spacing: 18

        PlainLabel
        {
          objectName: "presetMessageEditFullLabel"
          Layout.fillWidth: true
          Layout.leftMargin: 4
          Layout.rightMargin: 4
          visible: edit_screen.listFull
          wrapMode: Text.WordWrap
          color: theme.warningTextColor
          text: qsTr( "You have %1 preset messages, the most there can be: delete one to add another." ).arg( presetMessageListModel.maxCount )
          Accessible.role: Accessible.StaticText
          Accessible.name: text
        }

        SettingsSection
        {
          Layout.fillWidth: true

          // enter: nothing: the message itself is the text below, Save the page's action
          FieldRow
          {
            id: name_row
            objectName: "presetMessageNameRow"
            label: qsTr( "Name (optional)" )
            errorText: presetMessageListModel.nameProblem( name_row.text )
          }

          // The text, several lines as it will be sent: Return is a new
          // line here, never Save. The composer's counter in the last 500
          // characters of a message.
          Item
          {
            id: text_row
            readonly property int length: text_area.length
            readonly property bool isOverLimit: length > appController.maxChatTextLength
            Layout.fillWidth: true
            implicitHeight: text_column.implicitHeight + 20

            ColumnLayout
            {
              id: text_column
              anchors.left: parent.left
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              anchors.leftMargin: 14
              anchors.rightMargin: 14
              spacing: 4

              Label
              {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: qsTr( "Text" )
                wrapMode: Text.Wrap
                font.pointSize: theme.fontSizeCaption
                color: theme.textSecondaryColor
              }

              ManyLineField
              {
                id: text_area
                objectName: "presetMessageTextArea"
                Layout.fillWidth: true
                Layout.minimumHeight: Math.ceil( font.pixelSize * 1.3 ) * 4 + topPadding + bottomPadding
                wrapMode: TextArea.Wrap
                verticalAlignment: TextArea.AlignTop // FluentWinUI3 centres a text area's text
                color: theme.textPrimaryColor
                Accessible.name: qsTr( "Text" )
                Accessible.description: text_row.isOverLimit ? text_limit_label.text : ""
              }

              PlainLabel
              {
                id: text_limit_label
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                visible: text_row.length > appController.maxChatTextLength - 500
                wrapMode: Text.WordWrap
                font.pointSize: theme.fontSizeCaption
                color: text_row.isOverLimit ? theme.dangerColor : theme.textSecondaryColor
                text: text_row.isOverLimit
                  ? qsTr( "Too long for a message: %1 of %2 characters." ).arg( text_row.length ).arg( appController.maxChatTextLength )
                  : qsTr( "%1 of %2 characters" ).arg( text_row.length ).arg( appController.maxChatTextLength )
              }
            }
          }
        }
      }
    }

    // The page's ways on, pinned under the text: Delete (an existing one only) beside Save, Save on the right.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: content_column.width

      // Outlined in the danger colour, never a filled red block: the word
      // says what it does, the red repeats it.
      ActionButton
      {
        id: delete_button
        objectName: "presetMessageDeleteButton"
        wide: true
        kind: "danger"
        Layout.fillWidth: true
        visible: !edit_screen.isNew
        text: qsTr( "Delete" )
        iconName: "trash"
        onClicked: delete_dialog.open()
      }

      ActionButton
      {
        objectName: "presetMessageSaveButton"
        wide: true
        kind: "filled"
        Layout.fillWidth: true
        text: qsTr( "Save" )
        iconName: "check"
        enabled: edit_screen.canSave
        onClicked: edit_screen.save()
      }
    }
  }

  ConfirmDialog
  {
    id: delete_dialog
    objectName: "presetMessageEditDeleteDialog"
    anchors.centerIn: parent
    width: Math.min( edit_screen.width * 0.9, 320 )
    heading: qsTr( "Delete preset message" )
    actions: ConfirmAction
    {
      text: qsTr( "Delete" )
      accessibleName: qsTr( "Delete the preset message" )
      destructive: true
      onTriggered:
      {
        if( presetMessageListModel.remove( edit_screen.presetId ) )
          edit_screen.StackView.view.back()
      }
    }

    PlainLabel
    {
      width: delete_dialog.availableWidth
      wrapMode: Text.WordWrap
      //: %1 is the preset message's name, or its text's first line.
      text: qsTr( "\"%1\" will be deleted." ).arg( presetMessageListModel.preset( edit_screen.presetId ).label || "" )
    }
  }
}
