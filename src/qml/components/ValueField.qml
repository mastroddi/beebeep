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

// One value on one line, typed or shown, with its two options: the one
// field of every form row (FieldRow.qml) and of every value a person
// copies.
//
// - `concealable` makes it a secret: hidden at birth, the eye inside it at
//   its trailing end, following a password field's convention -- `eye`
//   while hidden (pressing shows), `eye-off` while shown; its word
//   ("Show"/"Hide") is its accessible name and tooltip. `shown` is false at
//   birth, false again whenever the field leaves the screen (a page pushed
//   over it, a folded section, a switch turned off) and dies with it:
//   nothing remembers a secret shown.
// - `copyable` adds the copy icon after it: the component only emits
//   copyRequested(); the page copies and hands its word for it back to
//   confirmCopy(), shown on the icon for a moment.
//
// Neither: a plain field, the platform's own (no eye, no room kept for
// one, no keyboard hints) but for the focus ring every field draws over its
// frame while it has the focus, a tap included, as the search field's
// accent border. Both: the console's password. **Two options, not
// a base and a derived field**: a QML type that inherits can only append
// children, and the eye must come before the copy. The eye and the copy are
// IconButton's `subtle` kind, the one look of an action on a value.
//
// Editable, the value is the platform style's own TextField with nothing of
// its behaviour touched (keyboard, IME, selection, paste, the platform's
// dots of the real length -- FieldRow.qml's rule) but echoMode following
// `shown`; reach it through `field` for focus or validation. `text` is the
// field's own text, whoever writes it. **A secret keeps a password field's
// keyboard hints while shown**: Qt drops "sensitive, no prediction, no
// auto-capitals" as soon as echoMode is Normal, so a phone would start
// predicting and learning the password the moment it is shown; they are set
// here for both states, and the keyboard sees no change when the eye is
// pressed. The field keeps the whole line; it leaves room at its trailing
// end so the text never runs under the eye.
//
// Read-only, it is a value, not a field: no frame, the system's fixed font
// (themeController.fixedFontFamily), never wrapped and never elided (it
// shrinks to fit if it must -- a person copies it by eye), not focusable as
// an input; a hidden secret is a fixed row of dots whatever its length.
//
// Used by: every FieldRow.qml -- concealable for the typed passwords
// (FirstRunScreen.qml, DatabaseRecoveryScreen.qml, the network password in
// SettingsNetworkScreen.qml), never copyable -- and ConsoleSettingsScreen.qml (the
// console's password: read-only, concealable and copyable).
Item
{
  id: value_field

  property alias text: text_field.text
  property bool shown: false
  property bool readOnly: false
  property bool copyable: false
  /** A secret: hidden at birth, with the eye. */
  property bool concealable: false
  property alias placeholderText: text_field.placeholderText
  property alias maximumLength: text_field.maximumLength
  property alias field: text_field
  /** What a screen reader calls the value: the label a person sees beside it (FieldRow.qml passes its own). */
  property string accessibleName
  /** Said after the name: the help or the error under the field, if any; the placeholder otherwise. */
  property string accessibleDescription

  signal copyRequested()

  /** The page copied on copyRequested(): message ("Copied") shows on the copy icon for a moment and is said to a screen reader. */
  function confirmCopy( message )
  {
    copy_button.confirm( message )
  }

  /** The eye's icon: a subtle IconButton's, smaller than a toolbar's. */
  readonly property int eyeIconSize: eye_button.iconSize
  /** What the text leaves free at the trailing end for the eye: the icon and a gap before it. */
  readonly property int eyeRoom: eyeIconSize + 6
  /** From the trailing edge to the icon: the field's own padding (set once the field exists), none after a value. */
  property real eyeInset: 4
  readonly property bool mirrored: LayoutMirroring.enabled

  onVisibleChanged:
  {
    if( !visible )
      shown = false
  }

  Layout.fillWidth: true
  implicitWidth: value_row.implicitWidth
  implicitHeight: value_row.implicitHeight

  RowLayout
  {
    id: value_row
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    spacing: 0

    // enter: each use of ValueField says what Enter does
    TextField
    {
      id: text_field
      objectName: "valueInput"
      Layout.fillWidth: true
      visible: !value_field.readOnly
      selectByMouse: true
      echoMode: value_field.concealable && !value_field.shown ? TextInput.Password : TextInput.Normal
      inputMethodHints: value_field.concealable ? Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText : Qt.ImhNone
      Accessible.role: Accessible.EditableText
      Accessible.name: value_field.accessibleName
      Accessible.description: value_field.accessibleDescription.length > 0 ? value_field.accessibleDescription : placeholderText
      Accessible.passwordEdit: value_field.concealable && !value_field.shown

      // The focus, drawn on every platform over the style's own frame,
      // which stays as it is: a field the finger or Tab reached is seen at
      // once, before its cursor first blinks (half a second after the focus
      // on iOS). Two pixels in the accent, against the style's one in its
      // border colour: a heavier line, not a colour alone.
      Rectangle
      {
        objectName: "focusRing"
        visible: text_field.activeFocus
        anchors.fill: parent
        radius: 4
        color: "transparent"
        border.width: 2
        border.color: theme.accentColor
      }

      // Room for the eye at the trailing end, so the text never runs under it.
      // **Bound only for a field that has the eye**: a binding, even one that
      // gives back the default, would replace the style's own padding, and a
      // plain field must stay the platform's to the pixel. The style's value
      // is read once and kept: binding a padding to itself would loop.
      Component.onCompleted:
      {
        if( !value_field.concealable || value_field.readOnly )
          return
        const style_left_padding = leftPadding
        const style_right_padding = rightPadding
        leftPadding = Qt.binding( function() { return style_left_padding + ( value_field.mirrored ? value_field.eyeRoom : 0 ) } )
        rightPadding = Qt.binding( function() { return style_right_padding + ( value_field.mirrored ? 0 : value_field.eyeRoom ) } )
        value_field.eyeInset = value_field.mirrored ? style_left_padding : style_right_padding
      }
    }

    PlainLabel
    {
      id: value_label
      objectName: "valueText"
      Layout.fillWidth: true
      visible: value_field.readOnly
      // A fixed row of dots whatever the length: nothing moves when the eye is pressed.
      text: value_field.shown || !value_field.concealable ? text_field.text : "•".repeat( 10 )
      // The name, then the value itself only while it is shown: a hidden secret is never read aloud.
      Accessible.role: Accessible.StaticText
      Accessible.name: value_field.accessibleName
      Accessible.description: value_field.shown || !value_field.concealable ? text_field.text : ""
      horizontalAlignment: Text.AlignLeft
      leftPadding: value_field.concealable && value_field.mirrored ? value_field.eyeRoom : 0
      rightPadding: value_field.concealable && !value_field.mirrored ? value_field.eyeRoom : 0
      color: theme.textSecondaryColor
      font.family: themeController.fixedFontFamily // the system's own fixed font, on every desktop
      font.pointSize: theme.fontSizeBody
      wrapMode: Text.NoWrap
      fontSizeMode: Text.HorizontalFit
      minimumPointSize: 6
    }

    // The eye, inside the field (or after the value) at its trailing end: a
    // zero-width slot right after it, the button reaching back over it. The
    // icon small and grey, as a password field draws it; the touch target
    // the full one every IconButton has, past the field's frame if it must.
    // Being after the field in the tree, Tab reaches it right after the field.
    Item
    {
      Layout.preferredWidth: 0
      Layout.fillHeight: true
      visible: value_field.concealable

      IconButton
      {
        id: eye_button
        objectName: "showPasswordButton"
        subtle: true
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.left // mirrored under a right-to-left layout, as the row is
        anchors.rightMargin: value_field.eyeInset + value_field.eyeIconSize / 2 - width / 2
        name: value_field.shown ? "eye-off" : "eye"
        Accessible.description: value_field.accessibleName // which value: a page may hold more than one
        text: value_field.shown
          ? qsTr( "Hide" )
          //: A button: the verb.
          : qsTr( "Show" )
        onClicked: value_field.shown = !value_field.shown
      }
    }

    IconButton
    {
      id: copy_button
      objectName: "copyValueButton"
      visible: value_field.copyable
      subtle: true
      name: "copy"
      text: qsTr( "Copy" )
      Accessible.description: value_field.accessibleName
      onClicked: value_field.copyRequested()
    }
  }
}
