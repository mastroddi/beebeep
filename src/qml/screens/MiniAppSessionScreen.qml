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
import "../components"

// The screen of every mini-app bundle (MiniAppPlugin's sessionScreenUrl),
// inside PluginSessionScreen's frame: it receives `session` -- the
// mirror of the MiniAppSession, asked through MiniAppLaunch -- and
// `sessionId`. The page goes in a web view when one
// can be created (miniAppView.webViewInUse), otherwise to the system
// browser, and the screen says so once with a button to open it again.
// **On a phone the web view is not this screen's**: a MiniAppViewHost
// keeps it for the session (the page outlives a Back), and this screen
// borrows it while it is shown. In a desktop's game window it makes its
// own, the window living as long as the game. The browser route and a
// view of its own make a new launch at every open: a page still open
// elsewhere is replaced (closed as "replaced") and resumes from the
// host's state.
// `obscured` is set by the frame while something of the window covers it;
// the native view is hidden then.
Item
{
  id: mini_app_screen

  property string sessionId: ""
  property var session: null
  property bool obscured: false
  property url pageUrl
  property bool browserOpened: false
  // One launch per time the page is served: a launch spends a one-time token and replaces the page before it.
  property bool launched: false

  readonly property bool useWebView: miniAppView.webViewInUse
  // A phone's host of the session's view, when there is one: then nothing here launches or makes a view.
  readonly property var viewHost: mini_app_screen.sessionId.length > 0 ? miniAppView.host( mini_app_screen.sessionId ) : null
  readonly property string gameName: pluginController.session( mini_app_screen.sessionId ).pluginName || ""

  function launch()
  {
    if( mini_app_screen.viewHost )
      return // the host launched it once, and keeps it
    // The page is served a moment after the screen opens, and not at all while the session is paused.
    if( !mini_app_screen.session || !mini_app_screen.session.ready )
    {
      mini_app_screen.launched = false
      return
    }
    if( mini_app_screen.launched )
      return
    mini_app_screen.launched = true
    mini_app_screen.openPage()
  }

  // A new launch, whether it is the first or the person asked again.
  function openPage()
  {
    if( !mini_app_screen.session || !mini_app_screen.session.ready )
      return
    if( mini_app_screen.useWebView )
      page_launch.newPage()
    else
      page_launch.openInBrowser()
  }

  // Later, not now: the launcher's own `session` follows this one through a binding, told by the same change.
  onSessionChanged: Qt.callLater( mini_app_screen.launch )

  Connections
  {
    target: mini_app_screen.session
    function onReadyChanged() { mini_app_screen.launch() }
  }

  MiniAppLaunch
  {
    id: page_launch
    session: mini_app_screen.session
    onPageReady: function( page_url ) { mini_app_screen.pageUrl = page_url }
    // The desktop answers after the call: a refusal comes a moment later, and says false again.
    onBrowserAnswered: function( opened ) { mini_app_screen.browserOpened = opened }
  }

  // Where a phone's host puts its view while this screen is shown.
  Item
  {
    id: borrowed_place
    anchors.fill: parent
  }

  property var borrowedFrom: null

  onViewHostChanged:
  {
    if( mini_app_screen.borrowedFrom )
      mini_app_screen.borrowedFrom.giveBack( borrowed_place )
    mini_app_screen.borrowedFrom = mini_app_screen.viewHost
    if( mini_app_screen.viewHost )
      mini_app_screen.viewHost.borrow( borrowed_place )
  }
  Component.onDestruction:
  {
    if( mini_app_screen.borrowedFrom )
      mini_app_screen.borrowedFrom.giveBack( borrowed_place )
  }

  Loader
  {
    id: web_view_loader
    anchors.fill: parent
    active: mini_app_screen.useWebView && mini_app_screen.session !== null && !mini_app_screen.viewHost
    source: "MiniAppWebView.qml"
    onLoaded:
    {
      item.url = mini_app_screen.pageUrl
    }
  }

  Binding
  {
    target: web_view_loader.item
    property: "shown"
    value: !mini_app_screen.obscured
    when: web_view_loader.item !== null
  }

  Binding
  {
    target: web_view_loader.item
    property: "url"
    value: mini_app_screen.pageUrl
    when: web_view_loader.item !== null
  }

  ColumnLayout
  {
    visible: !mini_app_screen.useWebView
    anchors.centerIn: parent
    width: Math.min( parent.width * 0.85, 420 )
    spacing: 16

    PlainLabel
    {
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      color: theme.textPrimaryColor
      text: mini_app_screen.browserOpened
            ? qsTr( "%1 is open in your browser." ).arg( mini_app_screen.gameName )
            : qsTr( "%1 could not be opened in your browser." ).arg( mini_app_screen.gameName )
    }

    // What would bring the game inside BeeBEEP, where something is missing: Linux's add-on, Windows' runtime.
    PlainLabel
    {
      Layout.fillWidth: true
      visible: text.length > 0
      horizontalAlignment: Text.AlignHCenter
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: miniAppView.browserReason === "noWebView2"
            //: "Microsoft Edge WebView2 Runtime" is Microsoft's product name: keep it as it is, with the no-break space
            //: (\u00a0) that keeps "WebView2 Runtime" on one line.
            ? qsTr( "To use Mini Apps inside BeeBEEP, install the Microsoft Edge WebView2\u00a0Runtime." )
            : miniAppView.browserReason === "noBackend" && Qt.platform.os === "linux"
              ? qsTr( "To use Mini Apps inside BeeBEEP, install the beebeep-webview package." )
              : ""
    }

    ActionButton
    {
      Layout.alignment: Qt.AlignHCenter
      iconName: "globe"
      text: qsTr( "Open again" )
      onClicked: mini_app_screen.openPage()
    }
  }
}
