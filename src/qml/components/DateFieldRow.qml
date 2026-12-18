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
import QtQuick.Templates as T

// A "label over a date" row inside a SettingsSection card, FieldRow's
// sibling for a date that may be left empty -- the birth date on
// HomeScreen.qml. It shows the date in words (dateText, the screen's) or
// "Not set"; a tap, or Enter or Space with the keyboard, opens a
// DatePicker on it, whose Done and Clear change isoText and whose Cancel
// changes nothing.
//
// **Wheels, never three lists**: a list of 31 days is no control for a
// phone, and three lists can say 31 February. The picker cannot show a
// date outside its bounds or a day its month lacks, so this row has no
// message to show under it.
//
// **The value is ISO text** ("" or "yyyy-MM-dd"), never a JS Date: a Date
// carries a time and a time zone, and a midnight shifted by one hour is
// the previous day.
//
// **`touched`, so a date the picker cannot show is never erased**: load()
// keeps any date as it is, one outside the bounds too (an import's 1850,
// or one past a clock running behind), and shows it in words; the picker
// opens on the nearer bound, and a screen saves isoText only once the
// user chose Done or Clear here.
//
// **A Control, not a plain Item**: it says how the focus came to it
// (focusReason), so the page brings it into sight for the keyboard alone.
T.Control
{
  id: date_field_row

  property string label
  /** Only one's contacts see the value: FieldRow's contacts icon after the label, its meaning in the description (HomeScreen.qml). */
  property bool marked: false
  /** "" or "yyyy-MM-dd": what load() set, then what the picker's Done or Clear chose. */
  property string isoText
  /** isoText in words, the screen's (appController.birthDateText( isoText )); "" shows "Not set". */
  property string dateText
  /** The picker's bounds and the date it starts at on no date -- DatePicker.qml. */
  property alias earliestDate: date_picker.earliestDate
  property alias latestDate: date_picker.latestDate
  property alias startDate: date_picker.startDate
  /** True once the user chose Done or Clear in the picker since the last load(). */
  property bool touched: false
  /** True while the picker was opened with Enter or Space: its closing gives the focus back to the row. */
  property bool openedByKeyboard: false
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false
  readonly property alias picker: date_picker

  /** Shows iso_text ("" or "yyyy-MM-dd", any date) as it is; not a change by the user. */
  function load( iso_text )
  {
    isoText = iso_text
    touched = false
  }

  /** Emitted right before the picker opens -- the moment to refresh a bound that moves, such as today. */
  signal pickerOpening()

  /** Opens the picker on isoText; with by_keyboard the focus comes back to the row when it closes. */
  function openPicker( by_keyboard )
  {
    date_field_row.pickerOpening()
    date_field_row.openedByKeyboard = by_keyboard
    date_picker.date = date_field_row.isoText
    date_picker.open()
  }

  Layout.fillWidth: true
  implicitHeight: Math.max( theme.touchTargetSize + 8, content_row.implicitHeight + 20 )
  activeFocusOnTab: true
  Accessible.role: Accessible.Button
  Accessible.name: date_field_row.label
  Accessible.description: date_field_row.marked ? value_label.text + ". " + qsTr( "Only your contacts see this value." ) : value_label.text
  Accessible.onPressAction: date_field_row.openPicker( false )
  Keys.onReturnPressed: date_field_row.openPicker( true )
  Keys.onEnterPressed: date_field_row.openPicker( true )
  Keys.onSpacePressed: date_field_row.openPicker( true )

  Rectangle
  {
    anchors.fill: parent
    color: press_area.pressed ? theme.accentSoftColor : "transparent"
    border.width: date_field_row.activeFocus ? 2 : 0
    border.color: theme.accentColor
  }

  MouseArea
  {
    id: press_area
    anchors.fill: parent
    onClicked: date_field_row.openPicker( false )
  }

  RowLayout
  {
    id: content_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    anchors.leftMargin: 14
    anchors.rightMargin: 14
    spacing: 12

    ColumnLayout
    {
      id: content_column
      Layout.fillWidth: true
      spacing: 4

      RowLayout
      {
        Layout.fillWidth: true
        visible: date_field_row.label.length > 0
        spacing: 4

        PlainLabel
        {
          id: label_text
          horizontalAlignment: Text.AlignLeft
          // As FieldRow's: as wide as its words, the icon right after them; a longer language takes a second line.
          // Of the column, never of this very row, which asks the label its width: the two went round each other when the text size changed.
          Layout.maximumWidth: content_column.width - ( contacts_mark.visible ? contacts_mark.width + 4 : 0 )
          text: date_field_row.label
          wrapMode: Text.Wrap
          font.pointSize: theme.fontSizeCaption
          color: theme.textSecondaryColor
        }

        Icon
        {
          id: contacts_mark
          objectName: "dateFieldRowContactsMark"
          visible: date_field_row.marked
          name: "users"
          size: Math.round( label_text.font.pixelSize > 0 ? label_text.font.pixelSize * 1.15 : 14 )
          color: theme.textSecondaryColor
          Accessible.ignored: true // read as its meaning, in the row's description
        }
      }

      PlainLabel
      {
        id: value_label
        objectName: "valueLabel"
        horizontalAlignment: Text.AlignLeft
        Layout.fillWidth: true
        //: A value that has not been chosen yet.
        text: date_field_row.dateText.length > 0 ? date_field_row.dateText : qsTr( "Not set" )
        wrapMode: Text.WordWrap
        color: date_field_row.dateText.length > 0 ? theme.textPrimaryColor : theme.textSecondaryColor
      }
    }

    Icon
    {
      name: "chevron-down"
      size: 18
      color: theme.textDisabledColor
    }
  }

  Rectangle
  {
    visible: date_field_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14
    color: theme.dividerColor
  }

  DatePicker
  {
    id: date_picker
    locale: date_field_row.locale // the month names and the wheels' order: the screen gives BeeBEEP's language (appController.languageLocale)
    title: date_field_row.label
    onEdited:
    {
      date_field_row.isoText = date_picker.date
      date_field_row.touched = true
    }
    onClosed:
    {
      if( date_field_row.openedByKeyboard )
        date_field_row.forceActiveFocus( Qt.TabFocusReason )
    }
  }
}
