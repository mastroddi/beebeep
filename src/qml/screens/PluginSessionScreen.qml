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

// BeeBEEP's generic screen around a plugin session: the header (plugin
// and mode, the participants), End behind a confirmation, and a Loader on
// the plugin's own QML (PluginManifest::sessionScreenUrl), which receives
// `session` -- the mirror of the session's state object, or its GUI part -- and
// `sessionId`, and nothing else. Back leaves the session running; End
// ends it for everybody. The plugin's item is unloaded the moment the
// session stops running here (its object is gone with it) and loaded
// again on a resume.
Item
{
  id: plugin_session_screen

  /** A session's screen takes the whole window, the game's notices kept clear by gameNoticeClearance (ScreenStack.ownsBottomEdge()). */
  readonly property bool ownsBottomEdge: true

  property string sessionId: ""
  property var fields: pluginController.session( plugin_session_screen.sessionId )
  readonly property bool isRunning: plugin_session_screen.fields.state === "active"
  /**
   * The header's and the window's title. One name when the mode is called as its plugin (a screen share's):
   * never the same name twice; a mode that rings by its own name alone ("Voice call"), as a phone's call screen.
   */
  readonly property string title: plugin_session_screen.fields.rings === true ? ( plugin_session_screen.fields.modeName || "" )
    : plugin_session_screen.fields.modeName && plugin_session_screen.fields.modeName !== plugin_session_screen.fields.pluginName ? qsTr( "%1 · %2", "plugin name · mode name" ).arg( plugin_session_screen.fields.pluginName || "" ).arg( plugin_session_screen.fields.modeName )
    : ( plugin_session_screen.fields.pluginName || "" )

  function refresh()
  {
    plugin_session_screen.fields = pluginController.session( plugin_session_screen.sessionId )
    plugin_session_screen.bindSession()
  }

  function bindSession()
  {
    if( !screen_loader.item )
      return
    // Who takes part, with what an avatar needs, for a screen that declares `participants`: written only on a
    // change, as `session` below.
    if( "participants" in screen_loader.item )
    {
      const participants = plugin_session_screen.fields.participants || []
      if( JSON.stringify( screen_loader.item.participants ) !== JSON.stringify( participants ) )
        screen_loader.item.participants = participants
    }
    // Written only on a change: a `var` write always notifies, and the plugin's bindings on `session` would
    // re-evaluate on every session event anywhere (a ListView over session.log losing its scroll position).
    const object = plugin_session_screen.isRunning ? pluginController.sessionScreenObject( plugin_session_screen.sessionId ) : null
    if( screen_loader.item.session !== object )
      screen_loader.item.session = object
  }

  /**
   * A plugin's screen that shows something at its own proportions (a shared screen) declares `preferredContentSize`,
   * 0 x 0 while it does not know it, and `contentChrome`, what it shows besides it; a window of its own reads both.
   */
  readonly property size preferredContentSize: screen_loader.item && screen_loader.item.preferredContentSize !== undefined
    ? screen_loader.item.preferredContentSize : Qt.size( 0, 0 )
  /** What this screen shows besides that content: the header, and the plugin's own `contentChrome`. */
  readonly property size contentChrome:
  {
    const own = screen_loader.item && screen_loader.item.contentChrome !== undefined ? screen_loader.item.contentChrome : Qt.size( 0, 0 )
    return Qt.size( own.width, own.height + session_header.height )
  }

  /** A host lends this screen the session's web view: native, drawn above the scene. */
  readonly property bool showsLentView: screen_loader.item !== null && screen_loader.item.viewHost !== undefined && screen_loader.item.viewHost !== null

  /**
   * **Only where the system draws no banner of ours** (systemBanner.available): there the page has the whole place, to
   * the bottom edge, and pads itself by the safe area. Otherwise, while a host lends this screen the session's web view, the view's place ends above a band of the
   * screen's own: the snackbar's place (the Shell reads it), since the view is native, drawn above the scene, and hides
   * while anything of the window is over it. **Always there while the view is lent**, a notice shown or not, so the page
   * never jumps. It holds a snackbar of two lines (the Shell cuts it there) with a gap above and below; the safe area
   * under it is the gap below where it is larger. 0 without a lent view: a desktop's window, a call, a page in the
   * browser.
   */
  readonly property real gameNoticeClearance: plugin_session_screen.showsLentView && !systemBanner.available
    ? 8 + 12 * 2 + Math.ceil( notice_metrics.lineSpacing ) * 2 + Math.max( 8, plugin_session_screen.SafeArea.margins.bottom )
    : 0
  // The snackbar's own measures (Shell.qml's notification_popup): 8 to the edge, a padding of 12, its text's font.
  FontMetrics
  {
    id: notice_metrics
    font: notice_font.font
  }
  Label
  {
    id: notice_font
    textFormat: Text.PlainText
    visible: false
  }

  /** False in a window of its own: the window's close is the way out, as WhatsApp Desktop's call window has no Back. */
  property bool hasBack: true

  /** End was pressed and, where it asks, confirmed: the session is on its way out, and what holds this screen asks nothing more. */
  property bool ending: false
  function end()
  {
    plugin_session_screen.ending = true
    pluginController.endSession( plugin_session_screen.sessionId )
  }

  /** Ends a game for one: in a stack the screen goes by itself (soloOver). */
  function endAlone()
  {
    plugin_session_screen.end()
    if( !plugin_session_screen.StackView.view )
      plugin_session_screen.leave()
  }

  /** Back or End where this screen is not on a stack: its own window, or a phone's page over everything, goes. */
  signal leaveRequested()

  // Back or End: off the stack, or what holds it told. In the Chats tab's
  // right column this screen may be the only item (no conversation was
  // open): its stack's back() then closes the column.
  function leave()
  {
    const stack = plugin_session_screen.StackView.view
    if( stack )
      stack.back()
    else
      plugin_session_screen.leaveRequested()
  }

  Connections
  {
    target: pluginController
    function onSessionsChanged() { plugin_session_screen.refresh() }
  }

  /** A game for one, remembered: an ended session's record may be gone, its `solo` with it. */
  property bool solo: false
  function rememberSolo()
  {
    if( plugin_session_screen.fields.solo !== undefined )
      plugin_session_screen.solo = plugin_session_screen.fields.solo
  }
  onFieldsChanged: plugin_session_screen.rememberSolo()
  Component.onCompleted: plugin_session_screen.rememberSolo()
  readonly property bool soloOver: plugin_session_screen.solo
                                   && ( plugin_session_screen.fields.state === undefined || plugin_session_screen.fields.state === "ended" )

  // **A game for one that ends takes its screen with it**, wherever it was
  // ended (its End, the Apps list's, the bar's): nobody else is at the table
  // to read "over", and the column goes back to what was under it -- when
  // the last one goes, the column closes and its placeholder is back. Gone
  // at once when on top; under another screen, as soon as it is shown again.
  // A window of its own closes by itself.
  function dropIfOver()
  {
    const stack = plugin_session_screen.StackView.view
    if( stack && plugin_session_screen.soloOver && plugin_session_screen.StackView.status === StackView.Active )
      stack.back()
  }
  onSoloOverChanged: Qt.callLater( plugin_session_screen.dropIfOver )
  StackView.onActivated: Qt.callLater( plugin_session_screen.dropIfOver )

  // **Seen**: on top of its stack and shown, or on screen by itself (a window of its own, a phone's whole screen),
  // in the active window. While seen, its notices are not shown and one already in the snackbar goes: the game says it.
  readonly property bool seen: ( plugin_session_screen.StackView.view !== null
                                   ? plugin_session_screen.StackView.status === StackView.Active && plugin_session_screen.StackView.view.shown
                                   : plugin_session_screen.visible )
                               && plugin_session_screen.sessionId.length > 0
                               && Window.active && notificationController.applicationInFront
                               && Window.visibility !== Window.Minimized && Window.visibility !== Window.Hidden
  /** The session this screen marked as seen: cleared by its own id, even once sessionId has moved on. */
  property string markedSeenSessionId: ""
  function stopBeingSeen()
  {
    notificationController.clearCurrentSessionId( plugin_session_screen.markedSeenSessionId )
    plugin_session_screen.markedSeenSessionId = ""
  }
  function markSeen()
  {
    plugin_session_screen.stopBeingSeen()
    if( plugin_session_screen.seen )
    {
      plugin_session_screen.markedSeenSessionId = plugin_session_screen.sessionId
      notificationController.setCurrentSessionId( plugin_session_screen.sessionId )
    }
  }
  onSeenChanged: plugin_session_screen.markSeen()
  onSessionIdChanged: plugin_session_screen.markSeen() // a phone's whole screen given to another session, seen all along
  Component.onDestruction: plugin_session_screen.stopBeingSeen()

  ColumnLayout
  {
    anchors.fill: parent
    spacing: 0

    PageHeader
    {
      id: session_header
      objectName: "pluginSessionHeader"
      Layout.fillWidth: true
      title: plugin_session_screen.title
      hasBack: plugin_session_screen.hasBack
      backShowsUnread: true
      // A call's screen says who, big: the header does not say it again; nor a game for one, whose one player is
      // the person looking at it. While a guest that lost the session is offered to continue it, whom the table waits
      // for -- BeeBEEP's words, the same for every mini app: the page plays the seat meanwhile.
      subtitle: plugin_session_screen.fields.rings === true || plugin_session_screen.fields.solo === true ? ""
        : ( plugin_session_screen.fields.waitingFor || [] ).length > 0
          //: A running session's header while a participant that left is offered to continue it: %1 is who (or several, comma separated).
          ? qsTr( "Waiting for %1" ).arg( plugin_session_screen.fields.waitingFor.join( ", " ) )
          : ( plugin_session_screen.fields.participants || [] ).map( function( p ) { return p.displayName } ).join( ", " )
      onBackRequested: plugin_session_screen.leave()
      actions: [
        // **Not for a mode that rings**: a call is hung up by its own button, on its screen and on the in-call
        // bar, at once and with no question -- as every phone and messenger ends a call.
        IconButton
        {
          objectName: "pluginSessionEndButton"
          visible: plugin_session_screen.fields.state !== undefined && plugin_session_screen.fields.state !== "ended" && plugin_session_screen.fields.rings !== true
          name: "close"
          //: A button: the verb.
          text: qsTr( "End" )
          onClicked:
          {
            // A game for one: nobody else to end it for, so no question but where the game would be lost.
            if( plugin_session_screen.fields.endLosesGame === true )
              leave_alone_dialog.open()
            else if( plugin_session_screen.fields.solo === true )
              plugin_session_screen.endAlone()
            else
              end_dialog.open()
          }
        }
      ]
    }

    // A screen that holds a native view (a mini-app's web view) declares `obscured`: hidden while anything of this window's
    // Overlay is shown over its place -- the End dialog, the Leave question, a menu, the snackbar where no band is.
    Binding
    {
      target: screen_loader.item
      property: "obscured"
      value: overlay_coverage.covered
      when: screen_loader.item !== null && screen_loader.item.obscured !== undefined
    }

    Loader
    {
      id: screen_loader
      Layout.fillWidth: true
      Layout.fillHeight: true
      active: plugin_session_screen.isRunning
      source: pluginController.sessionScreenUrl( plugin_session_screen.sessionId )
      onLoaded:
      {
        item.sessionId = plugin_session_screen.sessionId
        plugin_session_screen.bindSession()
      }
    }

    // The notices' band under a lent view (gameNoticeClearance): the screen's background, no border -- its margin, not a bar.
    Rectangle
    {
      objectName: "pluginSessionNoticeBand"
      Layout.fillWidth: true
      Layout.preferredHeight: plugin_session_screen.gameNoticeClearance
      visible: plugin_session_screen.gameNoticeClearance > 0
      color: theme.backgroundColor
    }

    // Not running here: paused (a persistent session after a restart, or put aside), or over.
    ColumnLayout
    {
      visible: !plugin_session_screen.isRunning
      Layout.fillWidth: true
      Layout.fillHeight: true
      spacing: 12

      // **The spacers also fill the width**: a layout is never wider than its widest child may grow, and the words and the
      // button keep their own width -- without these the column, and what it centres, stayed against the left edge.
      Item { Layout.fillHeight: true; Layout.fillWidth: true }

      PlainLabel
      {
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: plugin_session_screen.width * 0.8
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: theme.textSecondaryColor
        text: plugin_session_screen.fields.state === "suspended" ? qsTr( "Paused." )
              : plugin_session_screen.fields.state === "inviting" ? qsTr( "Waiting for the invitations to be answered." )
              : qsTr( "This session is over." )
      }

      ActionButton
      {
        objectName: "pluginSessionResumeButton"
        Layout.alignment: Qt.AlignHCenter
        visible: plugin_session_screen.fields.state === "suspended" && plugin_session_screen.fields.hasPlugin === true
        kind: "filled"
        iconName: "play"
        text: qsTr( "Resume" )
        onClicked: pluginController.resumeSession( plugin_session_screen.sessionId, true )
      }

      Item { Layout.fillHeight: true; Layout.fillWidth: true }
    }
  }

  OverlayCoverage
  {
    id: overlay_coverage
    area: screen_loader
  }

  LeaveGameDialog
  {
    id: leave_alone_dialog
    anchors.centerIn: parent
    width: Math.min( plugin_session_screen.width * 0.9, 340 )
    gameName: plugin_session_screen.fields.pluginName || ""
    alone: true
    onLeft: plugin_session_screen.endAlone()
  }

  ConfirmDialog
  {
    id: end_dialog
    anchors.centerIn: parent
    width: Math.min( plugin_session_screen.width * 0.9, 320 )
    heading: qsTr( "End session" )
    actions: ConfirmAction
    {
      text: qsTr( "End session" )
      accessibleName: qsTr( "End the session for everybody" )
      destructive: true
      onTriggered:
      {
        plugin_session_screen.end()
        plugin_session_screen.leave()
      }
    }

    Label
    {
      textFormat: Text.PlainText
      width: parent.width
      wrapMode: Text.WordWrap
      text: qsTr( "End this session for everybody?" )
    }
  }
}
