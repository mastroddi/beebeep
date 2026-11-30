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

// Opened by ChatsScreen.qml's own "+", in the Chats tab's right column -- a page, not a Dialog: a name
// TextField plus a real action is data entry, not a yes/no confirmation.
//
// On success, replace()s itself with GroupDetailScreen.qml rather than
// push()ing on top of it -- same "create-then-add" decision ChatsScreen.qml's
// own header comment describes (membership is a separate, later action on
// the resulting screen), just via replace() so the back button from
// GroupDetailScreen goes straight back to the list, never back through this
// now-pointless empty form.
Item
{
  id: create_group_screen

  // Picked once, up front, from the curated palette every profile colour
  // comes from (appController.availableColors) -- server-side
  // create_group would otherwise auto-assign one anyway
  // (ColorPalette::pickUnused()), but a client-side pick lets the preview
  // avatar below actually mean something before the group exists, and is
  // what actually gets sent (chatListModel.createGroup()'s own new
  // optional color arg) rather than being overwritten server-side.
  property string selectedColorHex: appController.availableColors[
    Math.floor( Math.random() * appController.availableColors.length ) ]

  // The rules the group starts with, kept here until it exists: nobody
  // invited by itself, members removed after the Settings default.
  property string addMode: "off"
  property int removeAfterDays: appController.groupMemberDays
  /** The name as if typed -- the console's gui_show, for the screenshots. */
  property alias typedName: name_row.text
  /** From Create until Core's answer, one turn later: the button waits, so a second press makes no second group. */
  property bool creating: false

  function createGroup()
  {
    if( create_group_screen.creating || name_row.text.length === 0 || name_row.errorText.length > 0 )
      return

    // The rules go with the group, in the same turn: it is never published with others.
    create_group_screen.creating = true
    chatListModel.createGroup( name_row.text, create_group_screen.selectedColorHex, create_group_screen.addMode, create_group_screen.removeAfterDays )
  }

  Connections
  {
    target: chatListModel
    enabled: create_group_screen.creating
    function onGroupCreated( group_id )
    {
      create_group_screen.creating = false
      if( group_id === 0 )
        return // refused: the screen stays, the name kept
      create_group_screen.StackView.view.replace(
        Qt.resolvedUrl( "GroupDetailScreen.qml" ),
        { groupId: group_id }
      )
    }
  }

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      Layout.fillWidth: true
      title: qsTr( "New group" )
      onBackRequested: create_group_screen.StackView.view.back()
    }

    Flickable
    {
      id: flickable
      objectName: "createGroupFlickable"
      Layout.fillWidth: true
      Layout.fillHeight: true
      contentWidth: width
      contentHeight: content_column.implicitHeight + 40
      clip: true
      ScrollBar.vertical: PageScrollBar { flickable: flickable }

      ColumnLayout
      {
        id: content_column
        // At most its stack's readable width, centred: cards do not stretch across a wide window.
        width: Math.min( parent.width - 32, create_group_screen.StackView.view?.readableWidth ?? parent.width )
        x: ( parent.width - width ) / 2
        y: 20
        spacing: 18

        // Live preview of the group's own future avatar -- id 0 never
        // resolves to a real Group/User (the group doesn't exist yet), so
        // UserAvatarImageProvider always falls through to its generated-
        // initials fallback (Avatar::generate( displayName, colorHex, ... )),
        // exactly what's wanted here. displayName tracks the name field
        // live, same as the eventual real group avatar would show.
        ColumnLayout
        {
          Layout.fillWidth: true
          spacing: 8

          AvatarImage
          {
            Layout.alignment: Qt.AlignHCenter
            width: theme.avatarProfileSize
            height: theme.avatarProfileSize
            userId: 0
            avatarVersion: 0
            displayName: name_row.text
            colorHex: create_group_screen.selectedColorHex

            MouseArea
            {
              anchors.fill: parent
              cursorShape: Qt.PointingHandCursor
              onClicked: create_group_screen.StackView.view.push(
                Qt.resolvedUrl( "ColorSelectorScreen.qml" ),
                {
                  currentColorHex: create_group_screen.selectedColorHex,
                  onColorPicked: function( hex ) { create_group_screen.selectedColorHex = hex }
                } )
            }
          }

          // As wide as the column and wrapping: as wide as its own text, it widened every card below.
          Label
          {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: formFactor.isTouch ? qsTr( "Tap the picture to change its color" ) : qsTr( "Click the picture to change its color" )
            color: theme.textSecondaryColor
            font.pointSize: theme.fontSizeCaption
          }
        }

        SettingsSection
        {
          Layout.fillWidth: true

          // enter: creates the group (the Connections below)
          FieldRow
          {
            id: name_row
            objectName: "createGroupNameRow"
            label: qsTr( "Group name" )
            // Quiet while still empty -- "Create" is simply disabled then.
            errorText: text.length > 0 ? appController.nameProblem( text ) : ""
            Component.onCompleted: field.forceActiveFocus()

            Connections
            {
              target: name_row.field
              function onAccepted() { create_group_screen.createGroup() }
            }
          }
        }

        // A group that keeps itself: the old "chat with everyone" of a
        // small office, as a group of one's own.
        GroupRulesCard
        {
          Layout.fillWidth: true
          addMode: create_group_screen.addMode
          removeAfterDays: create_group_screen.removeAfterDays
          onRulesEdited: function( add_mode, remove_after_days )
          {
            create_group_screen.addMode = add_mode
            create_group_screen.removeAfterDays = remove_after_days
          }
        }
      }
    }

    // The page's way on, pinned under the rules: never scrolled away on a short window.
    PinnedActionBar
    {
      Layout.fillWidth: true
      readableWidth: 320

      ActionButton
      {
        objectName: "createGroupButton"
        Layout.fillWidth: true
        wide: true
        kind: "filled"
        text: qsTr( "Create" )
        enabled: !create_group_screen.creating && name_row.composedText.length > 0 && name_row.errorText.length === 0
        onClicked: create_group_screen.createGroup()
      }
    }
  }
}
