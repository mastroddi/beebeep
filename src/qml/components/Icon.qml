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
import "IconSource.js" as IconSource

// One of assets/icons/' monochrome icons, tinted with a theme color, for
// the places a Button's own icon.color can't reach: a decorative glyph in
// a banner, a row, a chip. Interactive icons use IconButton.qml instead.
// Served by IconImageProvider ("image://icon/<name>/<color>") -- see its
// own header for why a provider and not an effect. Rasterized at the
// screen's device pixel ratio so it stays crisp on HiDPI, then laid out
// at the plain size.
//
// An Item wrapping the Image, not a bare Image: an Image's own
// implicitWidth/Height are read-only (the loaded pixel size -- size *
// devicePixelRatio here, i.e. too big on HiDPI), and a RowLayout/
// ColumnLayout sizes a child from exactly those. The wrapper owns the
// layout footprint; the Image just fills it.
Item
{
  id: icon

  /** File stem under assets/icons/, e.g. "chat" for chat.svg. */
  property string name
  property color color: theme.textPrimaryColor
  property int size: theme.iconSize
  /**
   * True for a glyph that points along the reading direction (a "forward"
   * chevron, the send arrow): drawn mirrored under a right-to-left layout
   * (Main.qml's LayoutMirroring). False, the default, for everything else --
   * a clock or a camera must never flip.
   */
  property bool mirrorInRtl: false

  implicitWidth: size
  implicitHeight: size
  width: size
  height: size

  Image
  {
    anchors.fill: parent
    source: icon.name.length > 0 ? "image://icon/" + IconSource.nameFor( icon.name, theme.platform ) + "/" + encodeURIComponent( icon.color.toString() ) : ""
    sourceSize: Qt.size( icon.size * Screen.devicePixelRatio, icon.size * Screen.devicePixelRatio )
    fillMode: Image.PreserveAspectFit
    smooth: true
    mirror: icon.mirrorInRtl && icon.LayoutMirroring.enabled
  }
}
