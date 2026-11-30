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

// Whether anything of the window's Overlay is shown over a place -- a
// dialog, a menu, the snackbar, a drawer pulled out: what a native view (a
// mini-app's web view, drawn above the scene on Windows, macOS, Android and
// iOS) must not cover, so the view hides while it is true. `area` is the
// view's place: a popup counts only where its rectangle meets it, so the
// snackbar at the top of a game's screen, over its header, leaves the game
// in sight. Without `area`, **safe by excess**: anything open counts,
// wherever it is in the window. A popup's item is visible only while the
// popup is shown (a closed Drawer's too), so one binding over the overlay's
// children says it: each child's `visible` and rectangle are read, so the
// binding follows every one of them, and the place's own geometry.
// **Deliberately the rectangle, not the popup's own word**: a popup that
// grows (a second line of text) into the place hides the view as before,
// rather than being drawn under it. Placed anywhere inside the window it
// watches.
Item
{
  id: overlay_coverage

  /** The place the native view takes; null: the whole window. */
  property Item area: null

  readonly property bool covered:
  {
    const overlay = overlay_coverage.Overlay.overlay
    if( !overlay )
      return false
    const area = overlay_coverage.area
    let place = null
    if( area )
    {
      // Its own x, y and size read, so the binding follows them; where its parents put it is read at each change of a popup.
      const own = Qt.rect( area.x, area.y, area.width, area.height )
      place = area.mapToItem( overlay, 0, 0, own.width, own.height )
    }
    const children = overlay.children
    for( let i = 0; i < children.length; ++i )
    {
      const child = children[ i ]
      if( !child.visible )
        continue
      if( !place )
        return true
      if( child.x < place.x + place.width && place.x < child.x + child.width
          && child.y < place.y + place.height && place.y < child.y + child.height )
        return true
    }
    return false
  }

  visible: false
  width: 0
  height: 0
}
