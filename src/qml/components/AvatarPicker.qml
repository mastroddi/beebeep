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

// The local user's own big avatar with an accent camera badge (opens
// AvatarPhotoChooser.qml: the gallery on a phone, the file dialog on a
// computer), factored out since FirstRunScreen.qml and HomeScreen.qml need
// the same picker. The camera badge always targets
// appController.updateAvatar() directly (never a generic callback) --
// neither call site edits anyone else's avatar. The picture chosen is
// cropped to a square first (AvatarPhotoChooser.qml's crop screen); what
// reaches Core::updateLocalAvatar() is that square.
//
// **The letters follow the name as it is typed**:
// displayName is the caller's field, not the stored name, so a newcomer
// sees at once how others will see them; a picture, once set, stays.
//
// The colour only matters for the generated-initials avatar shown before
// any real image is picked (AvatarImage falls back to it whenever there is
// none). colorHex is an explicit property and colorPicked(hex) an explicit
// signal rather than calls into AppController, since the colour is never
// applied at once: FirstRunScreen.qml stages it into its "Next", and
// HomeScreen.qml into its save-on-leave -- the same reasoning as either
// screen's display-name field deferring to its one submit action.
// **Two ways to choose it**: the welcome's row of swatches
// (`swatchesShown`, ColorPalette::swatches(): one tap, the chosen one
// ringed -- in place of a random colour on a tap of the picture, a gesture
// nobody found), and the profile editor's tap on the picture opening the
// whole palette (`opensColorPicker`, ColorSelectorScreen.qml).
// **As wide as what holds it** (Layout.fillWidth), its hint wrapping
// inside that width and centred: a hint as wide as its own text made the
// picker as wide, and a ColumnLayout never narrower than an item it does
// not fill -- at a large text size the whole page ran past a phone's edge.
Column
{
  id: avatar_picker
  spacing: 8
  Layout.fillWidth: true

  property string colorHex: appController.localColorHex
  /** The name the letters are drawn from: the caller's field as it is typed. */
  property string displayName: appController.localDisplayName
  /** The avatar's side; the badge and the comb follow it. */
  property int avatarSize: theme.avatarProfileSize
  /** The welcome's look: the avatar on a faint honeycomb, a row of swatches under it. */
  property bool swatchesShown: false
  /** False draws the avatar a fifth smaller (its comb and badge with it): a page that would not fit otherwise. */
  property bool large: true
  /** The avatar's side as drawn: avatarSize while large. */
  readonly property int shownAvatarSize: large ? avatarSize : Math.round( avatarSize * 0.8 )
  /** How much taller the picker is large than small: what a page adds back to measure itself at the large size. */
  readonly property int largeExtraHeight: boxHeight( avatarSize ) - boxHeight( Math.round( avatarSize * 0.8 ) )

  function boxHeight( side )
  {
    return swatchesShown ? Math.round( side * 104 / 92 ) : side
  }
  signal colorPicked( string hex )

  // HomeScreen.qml sets this true so tapping the avatar opens
  // ColorSelectorScreen.qml (the full curated palette). Kept as a property
  // + signal, not a hardcoded branch, since AvatarPicker itself has no
  // reliable way to reach the enclosing StackView from deep inside this
  // Column -- pushing ColorSelectorScreen is each call site's own job.
  property bool opensColorPicker: false
  signal colorPickerRequested()

  readonly property bool hasCustomAvatar: appController.localAvatarSet

  Item
  {
    anchors.horizontalCenter: parent.horizontalCenter
    // The comb's box, 132 x 104 for a 92 avatar; the avatar alone otherwise.
    width: avatar_picker.swatchesShown ? Math.round( avatar_picker.shownAvatarSize * 132 / 92 ) : avatar_picker.shownAvatarSize
    height: avatar_picker.boxHeight( avatar_picker.shownAvatarSize )

    // A faint honeycomb behind the avatar, as behind the network's hexagon on the next step.
    Repeater
    {
      model: avatar_picker.swatchesShown ? [ Qt.point( 16, 30 ), Qt.point( 116, 30 ), Qt.point( 10, 76 ), Qt.point( 122, 76 ), Qt.point( 66, 6 ), Qt.point( 66, 98 ) ] : []

      Hexagon
      {
        required property point modelData
        readonly property real unit: parent.width / 132
        width: 13 * Math.sqrt( 3 ) * unit + borderWidth
        height: 26 * unit + borderWidth
        x: modelData.x * unit - width / 2
        y: modelData.y * unit - height / 2
        borderColor: Qt.alpha( theme.honeyColor, 0.3 )
        borderWidth: 1.5
      }
    }

    Item
    {
      anchors.centerIn: parent
      width: avatar_picker.shownAvatarSize
      height: avatar_picker.shownAvatarSize

      AvatarImage
      {
        objectName: "avatarPickerImage"
        anchors.fill: parent
        userId: appController.localUserId
        avatarVersion: appController.localAvatarVersion
        displayName: avatar_picker.displayName
        colorHex: avatar_picker.colorHex

        MouseArea
        {
          anchors.fill: parent
          enabled: avatar_picker.opensColorPicker && !avatar_picker.hasCustomAvatar
          cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
          onClicked: avatar_picker.colorPickerRequested()
        }
      }

      AvatarCameraButton
      {
        id: avatar_camera
        side: Math.round( avatar_picker.shownAvatarSize * 0.34 )
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -overhang
        anchors.bottomMargin: -overhang
        onClicked: avatar_photo_chooser.open()
      }
    }
  }

  // Under the comb, whose lowest cell hangs a few pixels out of its box.
  Item
  {
    anchors.horizontalCenter: parent.horizontalCenter
    visible: avatar_picker.hasCustomAvatar
    width: remove_photo_button.width
    height: remove_photo_button.height + ( avatar_picker.swatchesShown ? 8 : 0 )

    RemovePhotoButton
    {
      id: remove_photo_button
      anchors.bottom: parent.bottom
      cameraButton: avatar_camera
    }
  }

  // The welcome's swatches: one tap, the chosen one ringed; each the platform's touch target, the dot drawn smaller.
  Row
  {
    objectName: "avatarSwatches"
    anchors.horizontalCenter: parent.horizontalCenter
    visible: avatar_picker.swatchesShown
    Accessible.role: Accessible.Grouping
    Accessible.name: qsTr( "Color" )

    Repeater
    {
      model: avatar_picker.swatchesShown ? appController.swatchColors : []

      AbstractButton
      {
        id: swatch
        objectName: "avatarSwatch"

        required property string modelData
        required property int index
        readonly property bool chosen: modelData.toUpperCase() === avatar_picker.colorHex.toUpperCase()

        implicitWidth: theme.touchTargetSize
        implicitHeight: theme.touchTargetSize
        padding: 0
        focusPolicy: Qt.StrongFocus
        background: null
        checkable: true // its own state, the one Windows hears; the owner decides the choice, so a tap's own turn is undone
        checked: swatch.chosen
        onToggled: toggle()
        Accessible.role: Accessible.RadioButton
        Accessible.name: qsTr( "Color %1" ).arg( index + 1 )
        Accessible.focusable: true
        Accessible.onPressAction: swatch.clicked()
        Keys.onReturnPressed: swatch.clicked()
        Keys.onEnterPressed: swatch.clicked()
        onClicked: avatar_picker.colorPicked( swatch.modelData )

        // The ring of the chosen one: never the colour alone, the ring says it.
        Rectangle
        {
          anchors.centerIn: parent
          width: 34
          height: 34
          radius: 17
          color: "transparent"
          border.width: 2
          border.color: swatch.visualFocus ? theme.accentColor : theme.textPrimaryColor
          visible: swatch.chosen || swatch.visualFocus
        }

        Rectangle
        {
          anchors.centerIn: parent
          width: 26
          height: 26
          radius: 13
          color: swatch.modelData
        }
      }
    }
  }

  Label
  {
    textFormat: Text.PlainText
    width: avatar_picker.width
    visible: avatar_picker.opensColorPicker && !avatar_picker.hasCustomAvatar
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.WordWrap
    // A touch screen is tapped, a computer clicked (formFactor.isTouch: the system, or the --form-factor forced).
    text: formFactor.isTouch ? qsTr( "Tap the picture to change its color" ) : qsTr( "Click the picture to change its color" )
    color: theme.textSecondaryColor
    font.pointSize: theme.fontSizeCaption
  }

  AvatarPhotoChooser
  {
    id: avatar_photo_chooser
    onChosen: function( png_bytes ) { appController.updateAvatar( png_bytes ) }
  }
}
