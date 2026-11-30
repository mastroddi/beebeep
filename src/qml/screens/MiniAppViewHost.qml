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
import "../components"

// On a phone, the keeper of one live mini-app session's web view (Shell.qml
// makes one per session that runs here, SessionScreenPlacement's "host"):
// the page outlives its screen, as Telegram keeps a mini app running behind
// a bar. **One view, launched once**: the session's screen never makes its
// own -- a second view would be a second page, and the first one replaced
// (closed as "replaced") -- it borrows this one (borrow()), and gives it
// back when it goes (giveBack()); the page never notices a Back. Parked
// here, the view is hidden (this item is) and keeps running. Gone, with
// its view, when the session stops running here (ended, suspended):
// `finished`.
Item
{
  id: mini_app_view_host

  property string sessionId: ""
  /** The mirror of the MiniAppSession while the session runs here; a resume makes a new one, and the page is launched again. */
  property var session: null
  /** The page is served: the moment to launch it. */
  readonly property bool sessionReady: !!mini_app_view_host.session && !!mini_app_view_host.session.ready
  /** The newLaunchUrl() asked of the session and not answered yet: its request id. */
  readonly property alias launchRequest: page_launch.request
  property string gameName: ""
  /** The Mini App's id: the parked session's bar shows its icon. */
  property string pluginId: ""
  /** Whom the session waits for: the guests this side, the host, offered to continue it (the session's waitingFor). */
  property var waitingFor: []
  /** The screens' placeholders holding the view, the latest last: a screen pushed over another gives it back to the one below. */
  property var borrowers: []
  property Item view: null
  property bool launched: false

  /** The view is on screen: borrowed by a placeholder that is itself shown (a screen under another in the stack is not). */
  readonly property bool onScreen: mini_app_view_host.borrowers.length > 0 && mini_app_view_host.borrowers[ mini_app_view_host.borrowers.length - 1 ].visible

  signal finished()

  anchors.fill: parent
  visible: false

  function refresh()
  {
    const fields = pluginController.session( mini_app_view_host.sessionId )
    mini_app_view_host.gameName = fields.pluginName || ""
    mini_app_view_host.pluginId = fields.pluginId || ""
    const waiting_for = fields.waitingFor || []
    if( JSON.stringify( waiting_for ) !== JSON.stringify( mini_app_view_host.waitingFor ) )
      mini_app_view_host.waitingFor = waiting_for
    if( fields.state !== "active" )
    {
      mini_app_view_host.finish()
      return
    }
    const object = pluginController.sessionScreenObject( mini_app_view_host.sessionId )
    if( object !== mini_app_view_host.session )
    {
      mini_app_view_host.session = object
      mini_app_view_host.launched = false
      mini_app_view_host.launch()
    }
  }

  // Once per session object, when its page is served; never again for a screen that comes back.
  function launch()
  {
    if( !mini_app_view_host.session || !mini_app_view_host.session.ready || mini_app_view_host.launched )
      return
    if( !mini_app_view_host.view )
    {
      // Created here only: the placement is "host" only where a web view backend exists (without one, creating it aborts).
      // **Owned by this host, lent to a screen**: made with the host as its parent, then shown where it is held; made inside a
      // screen's placeholder it would be the screen's, and destroyed with it at the first Back.
      const component = Qt.createComponent( "MiniAppWebView.qml" )
      mini_app_view_host.view = component.createObject( mini_app_view_host )
      mini_app_view_host.view.parent = mini_app_view_host.holder()
    }
    mini_app_view_host.launched = true
    // A fresh token's URL, minted on Core's side: the view loads it when the answer comes.
    page_launch.newPage()
  }

  function holder()
  {
    return mini_app_view_host.borrowers.length > 0 ? mini_app_view_host.borrowers[ mini_app_view_host.borrowers.length - 1 ] : mini_app_view_host
  }

  function borrow( placeholder )
  {
    mini_app_view_host.borrowers = mini_app_view_host.borrowers.filter( function( p ) { return p !== placeholder } ).concat( [ placeholder ] )
    if( mini_app_view_host.view )
      mini_app_view_host.view.parent = placeholder
  }

  function giveBack( placeholder )
  {
    mini_app_view_host.borrowers = mini_app_view_host.borrowers.filter( function( p ) { return p !== placeholder } )
    if( mini_app_view_host.view )
      mini_app_view_host.view.parent = mini_app_view_host.holder()
  }

  function finish()
  {
    if( mini_app_view_host.view )
    {
      mini_app_view_host.view.destroy()
      mini_app_view_host.view = null
    }
    mini_app_view_host.session = null
    mini_app_view_host.finished()
  }

  // Hidden while anything of the window covers its place (a dialog, a menu, the snackbar at the bottom) or a ring page
  // hides the shell.
  OverlayCoverage
  {
    id: coverage
    area: mini_app_view_host.view
  }

  Binding
  {
    target: mini_app_view_host.view
    property: "shown"
    value: mini_app_view_host.onScreen && !coverage.covered && !ringController.ringFullScreen
    when: mini_app_view_host.view !== null
  }

  Connections
  {
    target: pluginController
    function onSessionsChanged() { mini_app_view_host.refresh() }
  }

  onSessionReadyChanged: mini_app_view_host.launch()

  MiniAppLaunch
  {
    id: page_launch
    session: mini_app_view_host.session
    onPageReady: function( page_url )
    {
      if( mini_app_view_host.view )
        mini_app_view_host.view.url = page_url
    }
  }

  Component.onCompleted:
  {
    miniAppView.registerHost( mini_app_view_host.sessionId, mini_app_view_host )
    mini_app_view_host.refresh()
  }
  Component.onDestruction: miniAppView.unregisterHost( mini_app_view_host.sessionId, mini_app_view_host )
}
