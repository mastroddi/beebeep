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
import QtQuick.Dialogs

// The one way an avatar's picture is chosen, your own (AvatarPicker.qml,
// MyProfileScreen.qml) as a group's (GroupDetailScreen.qml): open(), then
// chosen( file_url ) once a picture is chosen and cropped -- nothing for a
// cancel. **The system's gallery where BeeBEEP has its picker**
// (mediaPicker.available: iOS, Android), one photo and no video, as
// WhatsApp and Telegram pick a profile or group picture on a phone; the
// file dialog elsewhere, a computer's. **Then the crop on every platform**
// (AvatarCropScreen.qml), as they do: the square chosen under a circle,
// written as a file of the picker's folder. The handler reads it at once
// (AvatarImagePreparer); it and the gallery's copy are removed right
// after, a cancel removes the copy too.
Item
{
  id: avatar_photo_chooser
  objectName: "avatarPhotoChooser"
  visible: false // nothing drawn, no room taken in a Column

  signal chosen( var png_bytes ) // the crop's PNG, in memory

  /** This chooser asked the gallery: its picked() answer is ours, nobody else's (the composer's strip asks the same picker). */
  property bool requested: false

  function open()
  {
    if( !mediaPicker.available )
    {
      avatar_file_dialog.open()
      return
    }
    if( mediaPicker.busy )
      return
    avatar_photo_chooser.requested = true
    mediaPicker.pickPhoto()
  }

  function localFileUrl( local_path )
  {
    const normalized = local_path.replace( /\\/g, "/" )
    return normalized.startsWith( "/" ) ? "file://" + normalized : "file:///" + normalized
  }

  /** The crop screen while it is made: null before the first picture and after the last. */
  readonly property var cropScreen: crop_loader.item

  /** The gallery's copy being cropped, removed once the crop is done or given up; empty for a file of the computer's own. */
  property string pickedPath: ""

  /** file_url under the crop screen; pickedPath the gallery's copy behind it, if any. */
  function crop( file_url, picked_path )
  {
    avatar_photo_chooser.pickedPath = picked_path
    if( !avatarCropper.begin( file_url ) )
    {
      avatar_photo_chooser.finish()
      return
    }
    crop_loader.active = true
    crop_loader.item.source = avatarCropper.pictureSource // the picture begin() took, through the picture reader
    crop_loader.item.open()
  }

  /** The crop done or given up: the gallery's copy goes, and the screen until the next time. */
  function finish()
  {
    mediaPicker.discard( avatar_photo_chooser.pickedPath )
    avatar_photo_chooser.pickedPath = ""
    Qt.callLater( () => { if( !crop_loader.item || !crop_loader.item.visible ) crop_loader.active = false } ) // kept if a new picture opened it meanwhile
  }

  Connections
  {
    target: mediaPicker
    enabled: avatar_photo_chooser.requested
    function onPicked( items )
    {
      const path = items[ 0 ].path
      avatar_photo_chooser.crop( avatar_photo_chooser.localFileUrl( path ), path )
    }
    function onBusyChanged()
    {
      if( !mediaPicker.busy )
        avatar_photo_chooser.requested = false // picked() and failed() come before the pick ends
    }
  }

  FileDialog
  {
    id: avatar_file_dialog
    title: qsTr( "Choose an avatar image" )
    nameFilters: [ qsTr( "Images (*.png *.jpg *.jpeg *.bmp *.gif)" ) ]
    onAccepted: avatar_photo_chooser.crop( selectedFile, "" )
  }

  // Made the first time a picture is cropped: most visits to these screens crop nothing.
  Loader
  {
    id: crop_loader
    active: false
    sourceComponent: AvatarCropScreen
    {
      onCroppedTo: ( png_bytes ) => avatar_photo_chooser.chosen( png_bytes )
      // Used or cancelled, once closed: a style that fades it out (FluentWinUI3) would lose its onClosed, and avatarCropper.end(), to an earlier unload.
      onClosed: avatar_photo_chooser.finish()
    }
  }
}
