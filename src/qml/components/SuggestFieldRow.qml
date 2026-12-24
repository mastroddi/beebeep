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

// A "label over a text field with suggestions" row inside a SettingsSection
// card: a name typed freely or picked from a short list -- the code's
// language (CodeComposeScreen.qml). FieldRow's look.
//
// **Not a ComboBox**: an editable ComboBox empties its text when its list
// changes, and here the list follows what is typed. The field is the
// platform style's own TextField; the chevron at its end opens the whole
// list -- `pinned` first (the last ones used), a line, then the rest of
// `choices` -- and typing shows only the names that contain what is typed,
// case ignored. Up and Down move through them (Down opens the list), Return
// takes the one marked or, with none marked, ends the field as it is;
// Escape closes the list. At most `visibleRows` rows show, the rest scroll
// with a bar always drawn. The text stays in the field throughout: the list
// never takes the focus, so a name the list does not hold is typed as
// easily as one it does. The bottom divider is managed by the enclosing
// SettingsSection.
Item
{
  id: suggest_field_row

  property string label
  property alias text: text_field.text
  property alias placeholderText: text_field.placeholderText
  property alias maximumLength: text_field.maximumLength
  property alias field: text_field
  /** Shown first in the whole list, above a line: the last ones used. Each one is also in `choices`. */
  property var pinned: []
  /** Every name offered, in the order shown. */
  property var choices: []
  /** At most this many rows show at once; the rest scroll. */
  property int visibleRows: 8
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false

  /** Return or Enter in the field with no name of the list marked. */
  signal accepted()

  /** True once something is typed: the list shows the matches only, until the chevron asks for all of it. */
  property bool filtering: false
  /**
   * The row Up and Down marked, -1 for none: **ours, not the ListView's
   * currentIndex**, which a new list sets back to its first row -- Return
   * would then take a name the person never chose ("C" would become Batch).
   */
  property int markedIndex: -1
  /** What the list shows, each {name, lineAbove}: everything (pinned first) or the names matching the text. */
  readonly property var rows:
  {
    const query = text_field.text.trim().toLowerCase()
    if( !suggest_field_row.filtering || query.length === 0 )
    {
      const pinned = suggest_field_row.pinned.filter( name => suggest_field_row.choices.indexOf( name ) >= 0 )
      const rest = suggest_field_row.choices.filter( name => pinned.indexOf( name ) < 0 )
      return pinned.map( name => ( { name: name, lineAbove: false } ) )
        .concat( rest.map( ( name, index ) => ( { name: name, lineAbove: index === 0 && pinned.length > 0 } ) ) )
    }
    return suggest_field_row.choices.filter( name => name.toLowerCase().indexOf( query ) >= 0 )
      .map( name => ( { name: name, lineAbove: false } ) )
  }

  function openList( all )
  {
    if( all )
      suggest_field_row.filtering = false
    suggest_field_row.markedIndex = -1
    if( suggest_field_row.rows.length > 0 )
      suggestions_popup.open()
    else
      suggestions_popup.close()
  }

  function choose( name )
  {
    text_field.text = name
    text_field.cursorPosition = name.length
    suggest_field_row.filtering = false
    suggestions_popup.close()
  }

  Layout.fillWidth: true
  implicitHeight: content_column.implicitHeight + 20

  ColumnLayout
  {
    id: content_column
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    spacing: 4

    PlainLabel
    {
      horizontalAlignment: Text.AlignLeft
      Layout.fillWidth: true
      visible: text.length > 0
      text: suggest_field_row.label
      wrapMode: Text.Wrap
      font.pointSize: theme.fontSizeCaption
      color: theme.textSecondaryColor
    }

    TextField
    {
      id: text_field
      objectName: "suggestFieldText"
      inputMethodHints: Qt.ImhNoFullscreen
      Layout.fillWidth: true
      rightPadding: chevron_button.width + 4
      Accessible.name: suggest_field_row.label
      Accessible.description: suggest_field_row.placeholderText

      onTextEdited:
      {
        suggest_field_row.filtering = true
        suggest_field_row.openList( false )
      }
      onActiveFocusChanged:
      {
        if( !text_field.activeFocus )
          suggestions_popup.close()
      }
      Keys.onDownPressed: ( event ) =>
      {
        if( !suggestions_popup.visible )
          suggest_field_row.openList( !suggest_field_row.filtering )
        else
          text_field.mark( Math.min( suggest_field_row.markedIndex + 1, suggest_field_row.rows.length - 1 ) )
      }
      Keys.onUpPressed: ( event ) =>
      {
        if( suggestions_popup.visible )
          text_field.mark( Math.max( suggest_field_row.markedIndex - 1, 0 ) )
      }
      Keys.onReturnPressed: ( event ) => text_field.takeMarkedOrAccept()
      Keys.onEnterPressed: ( event ) => text_field.takeMarkedOrAccept()
      Keys.onEscapePressed: ( event ) =>
      {
        // An open list is closed; otherwise Escape goes on to the screen (Back).
        if( suggestions_popup.visible )
          suggestions_popup.close()
        else
          event.accepted = false
      }

      function mark( index )
      {
        suggest_field_row.markedIndex = index
        suggestions_list.positionViewAtIndex( index, ListView.Contain )
      }

      function takeMarkedOrAccept()
      {
        if( suggestions_popup.visible && suggest_field_row.markedIndex >= 0 && suggest_field_row.markedIndex < suggest_field_row.rows.length )
          suggest_field_row.choose( suggest_field_row.rows[ suggest_field_row.markedIndex ].name )
        else
        {
          suggestions_popup.close()
          suggest_field_row.accepted()
        }
      }

      IconButton
      {
        id: chevron_button
        objectName: "suggestFieldChevron"
        subtle: true
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        // The platform's whole tap even beside a field drawn shorter: it runs past the field's top and bottom.
        height: Math.max( parent.height, theme.touchTargetSize )
        width: theme.touchTargetSize
        enabled: text_field.enabled
        name: suggestions_popup.visible ? "chevron-up" : "chevron-down"
        text: suggestions_popup.visible ? qsTr( "Hide the list" ) : qsTr( "Show the list" )
        onClicked:
        {
          if( suggestions_popup.visible )
            suggestions_popup.close()
          else
            suggest_field_row.openList( true )
          text_field.forceActiveFocus()
        }
      }

      Popup
      {
        id: suggestions_popup
        objectName: "suggestFieldPopup"
        y: text_field.height + 2
        width: text_field.width
        padding: 1
        // Each side too: FluentWinUI3's Popup sets the four itself, which padding alone does not override.
        leftPadding: padding
        rightPadding: padding
        topPadding: padding
        bottomPadding: padding
        focus: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        height: Math.min( suggestions_list.contentHeight, suggest_field_row.visibleRows * suggestions_list.rowHeight ) + topPadding + bottomPadding

        background: Rectangle
        {
          color: theme.surfaceColor
          border.color: theme.dividerColor
          radius: 4
        }

        contentItem: ListView
        {
          id: suggestions_list
          objectName: "suggestFieldList"
          readonly property real rowHeight: theme.touchTargetSize
          clip: true
          model: suggest_field_row.rows
          boundsBehavior: Flickable.StopAtBounds
          ScrollBar.vertical: ScrollBar
          {
            policy: suggestions_list.contentHeight > suggestions_list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
          }

          delegate: ItemDelegate
          {
            id: suggestion_row
            required property var modelData
            required property int index
            width: suggestions_list.width
            height: suggestions_list.rowHeight
            text: suggestion_row.modelData.name // plain: the caller's own list, the languages the code viewer knows
            highlighted: suggestion_row.index === suggest_field_row.markedIndex
            focusPolicy: Qt.NoFocus
            Accessible.name: suggestion_row.text
            Accessible.onPressAction: suggestion_row.click() // Qt tells a screen reader that a button can be pressed, never a list's row
            onClicked: suggest_field_row.choose( suggestion_row.modelData.name )

            // The line between the last ones used and the rest.
            Rectangle
            {
              visible: suggestion_row.modelData.lineAbove
              anchors.top: parent.top
              anchors.left: parent.left
              anchors.right: parent.right
              height: 1
              color: theme.dividerColor
            }
          }
        }
      }
    }
  }

  Rectangle
  {
    visible: suggest_field_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14
    color: theme.dividerColor
  }
}
