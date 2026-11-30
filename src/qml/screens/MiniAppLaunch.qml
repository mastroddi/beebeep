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

// One way for a screen to launch a mini-app's page, the same for a phone's
// MiniAppViewHost and a desktop's game window: `session` is the mirror of
// the MiniAppSession, which lives on Core's thread, so a launch is asked by
// name (invoke()) and answered later (invokeFinished), matched to its
// request. **A new launch spends a one-time token**: the caller decides
// when, this only asks and tells. The browser's refusal comes after the
// call has answered, as the session's `browserRefusals` growing.
QtObject
{
  id: mini_app_launch

  property var session: null
  /** The launch asked of the session and not answered yet: its request id, empty when none is waited for. */
  property string request: ""
  /** What the waited request asked: "newLaunchUrl" or "openInBrowser". */
  property string requestName: ""
  /** The session's refusals counted when the browser was last asked: one more since is this launch's refusal. */
  property int refusalsAtOpen: 0
  /** The refusal came before the call's own answer: that answer is then a refusal too. */
  property bool refusedEarly: false

  readonly property int browserRefusals: !!mini_app_launch.session && !!mini_app_launch.session.browserRefusals
                                         ? mini_app_launch.session.browserRefusals : 0

  /** The page's URL with its fresh token, for a web view. */
  signal pageReady( url page_url )
  /** The browser was asked: opened is false when it could not be (no route here, or the desktop refused it later). */
  signal browserAnswered( bool opened )

  /** A new launch for a web view: pageReady() with its URL. */
  function newPage()
  {
    mini_app_launch.ask( "newLaunchUrl" )
  }

  /** A new launch in the system browser: browserAnswered(). */
  function openInBrowser()
  {
    mini_app_launch.refusalsAtOpen = mini_app_launch.browserRefusals
    mini_app_launch.ask( "openInBrowser" )
  }

  /** Forgets a request still waited for: a new session object answers nothing of the old one's. */
  function forget()
  {
    mini_app_launch.request = ""
    mini_app_launch.requestName = ""
    mini_app_launch.refusalsAtOpen = mini_app_launch.browserRefusals
    mini_app_launch.refusedEarly = false
  }

  function ask( name )
  {
    if( !mini_app_launch.session )
      return
    mini_app_launch.requestName = name
    mini_app_launch.refusedEarly = false
    mini_app_launch.request = mini_app_launch.session.invoke( name )
  }

  onSessionChanged: mini_app_launch.forget()

  onBrowserRefusalsChanged:
  {
    if( mini_app_launch.browserRefusals > mini_app_launch.refusalsAtOpen )
    {
      mini_app_launch.refusalsAtOpen = mini_app_launch.browserRefusals
      if( mini_app_launch.requestName === "openInBrowser" )
        mini_app_launch.refusedEarly = true
      else
        mini_app_launch.browserAnswered( false )
    }
  }

  property Connections answers: Connections
  {
    target: mini_app_launch.session
    function onInvokeFinished( request_id, name, ok, value, refusal )
    {
      if( request_id !== mini_app_launch.request )
        return
      const asked = mini_app_launch.requestName
      const refused_early = mini_app_launch.refusedEarly
      mini_app_launch.refusedEarly = false
      mini_app_launch.request = ""
      mini_app_launch.requestName = ""
      if( asked === "newLaunchUrl" )
      {
        if( ok )
          mini_app_launch.pageReady( value )
      }
      else
        mini_app_launch.browserAnswered( ok && value === true && !refused_early )
    }
  }
}
