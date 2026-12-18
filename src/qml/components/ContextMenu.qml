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
import "IconSource.js" as IconSource

// The one context menu of every list row: a right click on a desktop or a
// long press by touch opens the same entries, each with its icon beside
// it. On a phone it is a sheet from the bottom ending in "Cancel"; on a
// larger screen a menu at the pointer, closed by Escape or a click
// outside, with no Cancel.
//
// entries: [ { action, text, icon, destructive, note, startsGroup } ], icon a file stem under
// assets/icons/, destructive (optional) drawing the entry's word and icon
// in the danger colour, as a destructive SettingsRow (a delete: the word
// says it, the colour repeats it), note (optional) muting an entry that
// cannot act now, the reason under its label (CardMenuItem's muted) -- it
// stays, as every action does, and still answers a press; startsGroup
// (optional) draws a line over the entry, the first of a new group. triggered( action )
// says which was chosen; the caller acts, the menu only closes.
Item
{
  id: context_menu

  property var entries: []
  readonly property bool asSheet: formFactor.isPhone
  readonly property bool opened: desktop_menu.opened || bottom_sheet.opened

  signal triggered( string action )

  /** Opens at x, y inside item: a menu there, or the sheet on a phone. */
  function popupAt( item, x, y )
  {
    if( context_menu.asSheet )
      bottom_sheet.open()
    else // under a right-to-left layout it opens leftwards of the pointer, along the reading direction
      desktop_menu.popup( item, context_menu.LayoutMirroring.enabled ? x - desktop_menu.implicitWidth : x, y )
  }

  /** Opens above item, its leading edges aligned -- a menu of the composer, at the window's bottom: a menu there, or the sheet on a phone. */
  function popupAbove( item )
  {
    if( context_menu.asSheet )
      bottom_sheet.open()
    else
      desktop_menu.popup( item, context_menu.LayoutMirroring.enabled ? item.width - desktop_menu.implicitWidth : 0, -desktop_menu.implicitHeight - 4 )
  }

  function close()
  {
    desktop_menu.close()
    bottom_sheet.close()
  }

  // The theme's card look, as MessageActionsPopup.qml's menu: rounded,
  // bordered, rows with a soft highlight -- a Quick Controls Menu underneath
  // for the pointer placement, the keyboard and Escape.
  Menu
  {
    id: desktop_menu
    padding: 4
    implicitWidth: Math.max( 200, contentItem.implicitWidth + leftPadding + rightPadding )

    background: Rectangle
    {
      implicitWidth: 200
      radius: theme.cardRadius
      color: theme.surfaceColor
      border.color: theme.dividerColor
      border.width: 1
    }

    Instantiator
    {
      model: context_menu.asSheet ? [] : context_menu.entries
      onObjectAdded: function( index, object ) { desktop_menu.insertItem( index, object ) }
      onObjectRemoved: function( index, object ) { desktop_menu.removeItem( object ) }

      delegate: CardMenuItem
      {
        required property var modelData
        text: modelData.text
        iconName: modelData.icon
        destructive: !!modelData.destructive
        note: modelData.note || ""
        muted: note.length > 0
        startsGroup: !!modelData.startsGroup
        onTriggered: context_menu.triggered( modelData.action )
      }
    }
  }

  Drawer
  {
    id: bottom_sheet
    edge: Qt.BottomEdge
    width: parent ? parent.width : 0
    height: sheet_column.implicitHeight + 16
    interactive: opened
    modal: true

    background: Rectangle
    {
      color: theme.surfaceColor
      radius: 12
      // Square at the bottom: only the top corners round.
      Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 12; color: theme.surfaceColor }
    }

    ColumnLayout
    {
      id: sheet_column
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.top: parent.top
      anchors.topMargin: 8
      spacing: 0

      Repeater
      {
        model: context_menu.asSheet ? context_menu.entries : []

        delegate: ItemDelegate
        {
          id: sheet_entry
          required property var modelData
          Layout.fillWidth: true
          implicitHeight: Math.max( theme.touchTargetSize + 4 + topInset, implicitContentHeight + topPadding + bottomPadding )
          topInset: modelData.startsGroup ? 9 : 0
          topPadding: 8 + topInset
          bottomPadding: 8
          leftPadding: 20
          rightPadding: 20
          text: modelData.text // plain: the menu's own words, or an installed app's mode names, which its manifest refuses with '<' or '>'
          readonly property string note: modelData.note || ""
          // Muted before destructive: an entry that cannot act now is never drawn in the colour of an act.
          readonly property color entryColor: note ? theme.textSecondaryColor : modelData.destructive ? theme.dangerColor : theme.textPrimaryColor
          Accessible.role: Accessible.MenuItem
          Accessible.name: text
          Accessible.description: note

          Rectangle
          {
            objectName: "sheetGroupLine"
            visible: !!sheet_entry.modelData.startsGroup
            y: 4
            width: parent.width
            height: 1
            color: theme.dividerColor
          }

          // A muted entry's reason under its word, wrapped, as the desktop menu's (CardMenuItem): never cut, the grey alone would not say it.
          contentItem: RowLayout
          {
            spacing: 16

            Icon
            {
              Layout.preferredWidth: 22
              Layout.preferredHeight: 22
              Layout.alignment: Qt.AlignVCenter
              size: 22
              name: sheet_entry.modelData.icon
              color: sheet_entry.entryColor
              Accessible.ignored: true
            }

            ColumnLayout
            {
              Layout.fillWidth: true
              Layout.alignment: Qt.AlignVCenter
              spacing: 2

              PlainLabel
              {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignLeft
                text: sheet_entry.text
                font: sheet_entry.font
                color: sheet_entry.entryColor
                wrapMode: Text.Wrap
              }

              PlainLabel
              {
                Layout.fillWidth: true
                visible: sheet_entry.note.length > 0
                horizontalAlignment: Text.AlignLeft
                text: sheet_entry.note
                color: theme.textSecondaryColor
                font.pointSize: theme.fontSizeCaption
                wrapMode: Text.Wrap
              }
            }
          }
          onClicked:
          {
            bottom_sheet.close()
            context_menu.triggered( modelData.action )
          }
        }
      }

      Rectangle
      {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.bottomMargin: 4
        implicitHeight: 1
        color: theme.dividerColor
      }

      ItemDelegate
      {
        Layout.fillWidth: true
        implicitHeight: theme.touchTargetSize + 4
        leftPadding: 20
        rightPadding: 20
        spacing: 16
        text: qsTr( "Cancel" )
        icon.source: IconSource.source( "close", theme.platform )
        icon.color: theme.textSecondaryColor
        icon.width: 22
        icon.height: 22
        Accessible.role: Accessible.MenuItem
        Accessible.name: text
        onClicked: bottom_sheet.close()
      }
    }
  }
}
