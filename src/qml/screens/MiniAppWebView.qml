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
import QtWebView

// The one place that creates a Qt WebView, so that MiniAppSessionScreen
// (in a desktop's game window) and MiniAppViewHost (on a phone) can create
// it only when a backend exists: with none, creating the item aborts the
// whole process. The page's address is set by whoever made it; `shown`
// false hides the native view so that a dialog can sit where it is (a
// native view is drawn above the scene on some platforms). It fills its
// parent, whichever it is: the host moves it into a screen and back.
WebView
{
  id: mini_app_web_view

  property bool shown: true

  // The native view's size put back to the item's when something else
  // changed it. **Deliberately here**: on iOS Qt WebView ties the native
  // view's size to a hidden window of its own, which takes the system's
  // default (160 x 160) a moment after the container sized the view; the
  // container does not look again, and the native view, a foreign window,
  // says nothing of its new size -- the page was drawn in a corner of its
  // place. So it is checked as the page loads, when that moment is past,
  // and whenever the item changes. Set from the item's rectangle in the
  // scene, as the container does; never while the item has no size yet.
  function matchNativeSize()
  {
    const native_window = mini_app_web_view.window
    if( !native_window || mini_app_web_view.width <= 0 || mini_app_web_view.height <= 0 )
      return
    const scene_rect = mini_app_web_view.mapToItem( null, 0, 0, mini_app_web_view.width, mini_app_web_view.height )
    const width = Math.round( scene_rect.width )
    const height = Math.round( scene_rect.height )
    if( native_window.width !== width )
      native_window.width = width
    if( native_window.height !== height )
      native_window.height = height
  }

  anchors.fill: parent
  visible: shown
  Accessible.role: Accessible.Pane
  Accessible.name: qsTr( "Mini App" )

  onLoadingChanged: mini_app_web_view.matchNativeSize()
  onLoadProgressChanged: mini_app_web_view.matchNativeSize()
  onWidthChanged: Qt.callLater( mini_app_web_view.matchNativeSize )
  onHeightChanged: Qt.callLater( mini_app_web_view.matchNativeSize )
  onVisibleChanged: Qt.callLater( mini_app_web_view.matchNativeSize )
}
