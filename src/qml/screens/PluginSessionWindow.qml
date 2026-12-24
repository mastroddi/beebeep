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

// A plugin session's screen in a window of its own
// (SessionScreenPlacement's "window"): a call or a screen share, and on the
// desktop a mini-app whose page is in a web view -- the game lives in this
// window while the person chats in the main one (as Telegram Desktop opens
// a mini app). The same PluginSessionScreen inside; created by Shell.qml,
// closed by its own End or Back or the system's close, and gone with the
// session when it ends elsewhere. **Closing a live game asks first**: the
// table ends for everyone (LeaveGameDialog), until a person can leave one
// alone. **A game for one asks only where closing loses it** (its session's
// `endLosesGame`): the cards against the computer, whose table goes with the
// session. One that keeps its own state in its page closes with no question
// and ends: opened again it goes on where it was. A game's window keeps its size and place
// per game. **A screen that shows something at its own proportions** (a
// shared screen: its `preferredContentSize`) gets its window sized to them
// once, as soon as the size is known -- at most 80 % of the screen's short
// side, never larger than the content's own pixels -- and centred again;
// a later change of the content's size, or a window the person already
// resized, is left alone.
ThemedWindow
{
  id: plugin_session_window

  property string sessionId: ""
  /** Set once the person chose to leave (or the session is over): the next close closes. */
  property bool leaving: false
  readonly property bool isGame: session_screen.fields.isBundle === true
  readonly property int defaultWidth: plugin_session_window.isGame ? 960 : 480
  readonly property int defaultHeight: plugin_session_window.isGame ? 720 : 640
  /** Sized to the content's proportions already, or decided not to be: once only. */
  property bool fittedToContent: false

  /** Emitted when the window is really going (a close the Leave question did not stop). */
  signal gone()

  width: plugin_session_window.defaultWidth
  height: plugin_session_window.defaultHeight
  minimumWidth: plugin_session_window.isGame ? 360 : 320
  minimumHeight: plugin_session_window.isGame ? 560 : 400
  color: theme.backgroundColor
  /**
   * Whom the window is with, its title's first part: the one other participant by name, more than one by their
   * group's name, nobody else (a game for one) none. The header inside keeps the service: its subtitle already
   * names who takes part.
   */
  readonly property string withWhom:
  {
    const others = ( session_screen.fields.participants || [] ).filter( function( p ) { return !p.isLocal } )
    if( others.length === 1 )
      return others[ 0 ].displayName || ""
    return others.length > 1 ? ( session_screen.fields.chatName || "" ) : ""
  }
  // The name first, as every title that names a person: "Alessandra - BeeChess" in the taskbar.
  //: A window's title: a person's name (or a group's) - the service ("Alessandra - BeeChess").
  title: plugin_session_window.withWhom.length > 0 && session_screen.title.length > 0
    ? qsTr( "%1 - %2" ).arg( plugin_session_window.withWhom ).arg( session_screen.title )
    : ( session_screen.title || Qt.application.name )

  /** The settings group a game's window keeps its geometry under: one per game. */
  function geometryGroup()
  {
    return "MiniAppWindow_" + ( session_screen.fields.pluginId || "game" )
  }

  /** Placed where the game's window was last time, else centred; then shown. Called by Shell.qml once the window exists. */
  function place()
  {
    // A game's own icon, BeeBEEP's for anything else: before the window is shown, so the taskbar never shows the other first.
    pluginController.applyMiniAppIcon( plugin_session_window, plugin_session_window.isGame ? ( session_screen.fields.pluginId || "" ) : "" )
    if( !plugin_session_window.isGame || !windowGeometryController.restoreWindowGeometry( plugin_session_window, plugin_session_window.geometryGroup() ) )
      windowGeometryController.centerWindow( plugin_session_window )
    plugin_session_window.fitToContent()
  }

  /** The window at the content's proportions, the first time they are known; a game keeps its own size. */
  function fitToContent()
  {
    const content = session_screen.preferredContentSize
    if( plugin_session_window.fittedToContent || plugin_session_window.isGame || content.width <= 0 || content.height <= 0 )
      return
    plugin_session_window.fittedToContent = true
    // **A window the person already resized is theirs**: the hint came late, the person's size stands.
    if( plugin_session_window.width !== plugin_session_window.defaultWidth || plugin_session_window.height !== plugin_session_window.defaultHeight )
      return
    windowGeometryController.fitWindowToContent( plugin_session_window, content, session_screen.contentChrome )
  }

  Connections
  {
    target: windowGeometryController
    function onWindowsReset()
    {
      const content = plugin_session_window.isGame ? Qt.size( 0, 0 ) : session_screen.preferredContentSize
      windowGeometryController.resetWindow( plugin_session_window, Qt.size( plugin_session_window.defaultWidth, plugin_session_window.defaultHeight ),
                                            content, session_screen.contentChrome )
    }
  }

  PluginSessionScreen
  {
    id: session_screen
    anchors.fill: parent
    sessionId: plugin_session_window.sessionId
    hasBack: false
    onLeaveRequested: plugin_session_window.close()
    onPreferredContentSizeChanged: plugin_session_window.fitToContent()
  }

  LeaveGameDialog
  {
    id: leave_dialog
    anchors.centerIn: parent
    width: Math.min( plugin_session_window.width * 0.9, 340 )
    gameName: session_screen.fields.pluginName || ""
    alone: session_screen.fields.solo === true
    onLeft:
    {
      plugin_session_window.leaving = true
      pluginController.endSession( plugin_session_window.sessionId )
      plugin_session_window.close()
    }
  }

  Connections
  {
    target: pluginController
    // **Deliberately the controller's own state, not the screen's `fields`**: the screen refreshes them on this same
    // signal, and a handler that ran first read the state before the end -- the window of a session ended by the other
    // side stayed open, empty, over everything.
    function onSessionsChanged()
    {
      const state = pluginController.session( plugin_session_window.sessionId ).state
      if( state === undefined || state === "ended" )
      {
        plugin_session_window.leaving = true
        plugin_session_window.close()
      }
    }
  }

  onClosing: ( close ) =>
  {
    const fields = pluginController.session( plugin_session_window.sessionId )
    // A game played now, by people at the table together: leaving is ending it for them, so it is asked; a game for one,
    // where it would be lost. A game by correspondence closes as it is (its page gone puts it aside); a call or a share has
    // its own Hang up and Stop. End already answered inside (`ending`): never a second question.
    const asks = fields.solo === true ? fields.endLosesGame === true : fields.isLive === true
    if( !plugin_session_window.leaving && !session_screen.ending && plugin_session_window.isGame && asks && fields.state === "active" )
    {
      close.accepted = false
      leave_dialog.open()
      return
    }
    if( plugin_session_window.isGame )
      windowGeometryController.saveWindowGeometry( plugin_session_window, plugin_session_window.geometryGroup() )
    if( fields.solo === true && fields.state === "active" )
    {
      plugin_session_window.leaving = true
      pluginController.endSession( plugin_session_window.sessionId )
    }
    plugin_session_window.gone()
    plugin_session_window.destroy()
  }
}
