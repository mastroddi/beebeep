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
import QtQuick.Effects

// Thin wrapper around the "useravatar" image provider (see
// src/ui/UserAvatarImageProvider.h) -- the one place that builds an
// image://useravatar/... URL, reused by every screen that needs an avatar
// instead of duplicating the encoding logic. Renders a real User/Group
// avatar when one exists, falling back to initials-on-a-color otherwise --
// which one applies is decided entirely on the C++ side, this component
// never needs to know.
//
// avatarVersion must be some value that changes whenever the underlying
// avatar does (e.g. UserListModel's own AvatarVersionRole,
// avatar().lastModified().toMSecsSinceEpoch()) -- baking it into the URL
// is what makes QML actually re-fetch the image instead of serving a
// stale cached one forever; the image provider itself never reads this
// value, only the fact that it changed matters. Callers set width/height
// explicitly (this component has no default size of its own).
//
// desaturated renders the exact same pixels in full grayscale via
// QtQuick.Effects' MultiEffect -- used by UsersScreen.qml's own row
// delegate to give immediate online/offline visibility (color = online,
// grayscale = offline) regardless of whether the avatar is a real
// user-supplied photo or BeeBEEP's own generated initials image:
// MultiEffect operates on rendered pixels, agnostic to which one this is.
// The underlying Image stays present but invisible either way -- MultiEffect
// captures it into an offscreen texture regardless of its own visible
// property, which is what lets exactly one element (the effect) always be
// what's actually shown, rather than toggling between two.
Item
{
  id: avatar_image

  property int userId: 0
  property var avatarVersion: 0
  property string displayName: ""
  property string colorHex: ""
  property bool desaturated: false
  /** A person's generated avatar even where they set a photo ("Show profile photos in the lists" off); a group keeps its picture. */
  property bool initialsOnly: false
  /** A group's placeholder (the people glyph) for a group not made yet, which the provider cannot find by its id. */
  property bool isGroup: false

  Image
  {
    id: source_image
    anchors.fill: parent
    visible: false
    fillMode: Image.PreserveAspectFit
    sourceSize: Qt.size( avatar_image.width, avatar_image.height )
    source: "image://useravatar/" + avatar_image.userId + "/" + avatar_image.avatarVersion + "/"
      + encodeURIComponent( avatar_image.displayName ) + "/" + encodeURIComponent( avatar_image.colorHex )
      + ( avatar_image.initialsOnly ? "/100/initials" : avatar_image.isGroup ? "/100/group" : "" )
  }

  MultiEffect
  {
    anchors.fill: parent
    source: source_image
    saturation: avatar_image.desaturated ? -1.0 : 0.0
  }
}
