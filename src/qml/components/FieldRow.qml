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

// An editable "label over text field" row inside a SettingsSection card
// -- the profile form (HomeScreen.qml), a group's name, a typed password.
// The TextField is the platform style's own (keyboard/IME/selection
// behavior untouched); reach it through `field` when a screen needs focus
// or validation. The bottom divider is managed by the enclosing
// SettingsSection.
//
// Two marks may follow the label, each drawn and never read as itself: the
// screen reader reads its meaning with the field's description instead.
// `mandatory`, an asterisk in the accent colour -- **never the danger
// colour, which says something is wrong** -- only where a form mixes a
// required field with optional ones; `marked`, the contacts icon -- only
// your contacts see the value (the profile).
//
// `secret` makes the row a password: hidden at birth, the eye inside the
// field at its trailing end, never a copy icon (ValueField.qml,
// concealable). **The field is always a ValueField's**, a plain one without
// `secret` (no eye, no room kept for it, no keyboard hints): an alias names
// one object for good, and every caller -- focus, validator,
// inputMethodHints, onAccepted, a Connections on `field` -- must find the
// same platform TextField whether the row holds a secret or not.
Item
{
  id: field_row

  property string label
  /** The field must be filled: an asterisk after the label, "Required" in its description. */
  property bool mandatory: false
  /** Only one's contacts see the value: the contacts icon after the label, its meaning in the description (HomeScreen.qml). */
  property bool marked: false
  /** A password: hidden at birth, with the eye (ValueField.qml). */
  property bool secret: false
  /** What a screen reader calls the field when the label does not name it (none, or a help sentence); the label then is its description. */
  property string accessibleName
  property alias text: value_input.text
  /** The text and the word a phone's keyboard is still composing (its preedit, outside `text` until committed): what an action's state reads. */
  readonly property string composedText: value_input.text + value_input.field.preeditText
  property alias placeholderText: value_input.placeholderText
  property alias field: value_input.field
  property alias maximumLength: value_input.maximumLength
  /** Shown in the danger color under the field while non-empty -- e.g. appController.nameProblem( text ). */
  property string errorText
  /** Managed by SettingsSection -- off on the card's last visible row. */
  property bool showDivider: true
  property bool dividerHooked: false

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

    RowLayout
    {
      Layout.fillWidth: true
      visible: field_row.label.length > 0
      spacing: 4

      PlainLabel
      {
        id: label_text
        objectName: "fieldRowLabel"
        horizontalAlignment: Text.AlignLeft
        // As wide as its words, the marks right after them; wrapped when the line is short.
        Layout.maximumWidth: content_column.width - ( mandatory_mark.visible ? mandatory_mark.implicitWidth + 4 : 0 )
                             - ( contacts_mark.visible ? contacts_mark.width + 4 : 0 )
        text: field_row.label
        wrapMode: Text.Wrap
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
      }

      PlainLabel
      {
        id: mandatory_mark
        objectName: "fieldRowMandatoryMark"
        visible: field_row.mandatory
        text: "*"
        font.pointSize: theme.fontSizeCaption
        font.bold: true
        color: theme.accentColor
        Layout.alignment: Qt.AlignTop
        Accessible.ignored: true // read as "Required", in the field's description
      }

      Icon
      {
        id: contacts_mark
        objectName: "fieldRowContactsMark"
        visible: field_row.marked
        name: "users"
        size: Math.round( label_text.font.pixelSize > 0 ? label_text.font.pixelSize * 1.15 : 14 )
        color: theme.textSecondaryColor
        Layout.alignment: Qt.AlignVCenter
        Accessible.ignored: true // read as its meaning, in the field's description
      }
    }

    // enter: each use of FieldRow says what Enter does
    ValueField
    {
      id: value_input
      Layout.fillWidth: true
      concealable: field_row.secret
      accessibleName: field_row.accessibleName.length > 0 ? field_row.accessibleName : field_row.label
      accessibleDescription: [ field_row.errorText.length > 0 ? field_row.errorText
                               : field_row.accessibleName.length > 0 ? field_row.label : "",
                               field_row.mandatory ? qsTr( "Required" ) : "",
                               field_row.marked ? qsTr( "Only your contacts see this value." ) : "" ]
                             .filter( part => part.length > 0 )
                             .map( ( part, index, parts ) => parts.length > 1 ? part.replace( /[.。]$/, "" ) : part ).join( ". " )
    }

    PlainLabel
    {
      horizontalAlignment: Text.AlignLeft
      Layout.fillWidth: true
      visible: text.length > 0
      text: field_row.errorText
      wrapMode: Text.WordWrap
      font.pointSize: theme.fontSizeCaption
      color: theme.dangerColor
    }
  }

  Rectangle
  {
    visible: field_row.showDivider
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    anchors.leftMargin: 14
    color: theme.dividerColor
  }
}
