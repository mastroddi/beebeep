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

// What a window says or asks over whatever it shows: the one snackbar, "open
// this file?" and "send the same file again?". One in the Shell, one in each
// chat's own window; which of them speaks is the Shell's choice. It fills its
// window and takes no press: only its popups do.
//
// **Its words are in the translations' "Shell"**, where they were born.
Item
{
  id: window_notices

  /** Something covers the window, or nobody sees it: a snackbar asked for meanwhile waits, and is shown for its whole time after. */
  property bool covered: false
  /** Nobody sees the window: in the tray, minimized. */
  property bool putAway: false
  /** The band under a game's lent web view, its height; 0 with none. The snackbar goes in it, two lines at most. */
  property real gameNoticeClearance: 0
  /** What stands at the window's bottom edge, under that band (the bottom tabs); 0 for nothing. */
  property real edgeClearance: 0
  /** What the snackbar stays above with no band (the bottom tabs, a composer); 0 for nothing. */
  property real bottomClearance: 0
  /** The system's margin at the bottom. */
  property real safeBottom: 0

  /**
   * The shown screen's content is a lent web view, above the scene, and the system can draw a notice over it: the notice
   * goes there (systemBanner), never in the snackbar, which the view would cover. One already in the snackbar moves.
   */
  property bool overAView: false

  readonly property alias popup: notification_popup
  readonly property alias label: notification_label
  readonly property alias timer: notification_timer
  readonly property alias openConfirmDialog: open_confirm_dialog
  readonly property alias openConfirmText: open_confirm_body
  readonly property alias sameFileDialog: same_file_dialog

  /** A tap on a snackbar that names a screen (a showScreen() name). */
  signal screenRequested( string screen )

  /** How long a line waits to be seen: older, it is dropped, never shown as if it had just happened. A question waits for its answer, however long. */
  readonly property int waitingLimitMsecs: 5 * 60 * 1000
  /** The time, the one asleep counted; a test gives its own. */
  property var clock: () => appController.bootMsecs()

  /** The snackbar that waits: its text, its time and since when; the last one asked for, as on the snackbar itself. */
  property var waitingSnackbar: null
  /** The plugin session the snackbar's text is about; empty for any other text. */
  property string snackbarSessionId: ""
  /** The screen a tap on the snackbar opens; empty: a tap does nothing. */
  property string snackbarScreen: ""
  /** The snackbar's button, { text, run }: what the person can do about the line at once (Open settings); null: none. */
  property var snackbarAction: null

  onCoveredChanged:
  {
    if( window_notices.covered || window_notices.waitingSnackbar === null )
      return
    const waiting = window_notices.waitingSnackbar
    window_notices.waitingSnackbar = null
    window_notices.showWaiting( waiting )
  }

  onOverAViewChanged:
  {
    if( !window_notices.overAView || !notification_popup.opened )
      return
    const action = window_notices.snackbarAction
    notification_timer.stop()
    notification_popup.close()
    window_notices.showSnackbar( notification_label.text, notification_timer.interval, window_notices.snackbarSessionId, window_notices.snackbarScreen, action )
  }

  // The banner is a phone's alone, and a phone has one window: no other notices hear it.
  Connections
  {
    target: systemBanner
    function onTapped()
    {
      if( window_notices.snackbarScreen.length > 0 )
        window_notices.screenRequested( window_notices.snackbarScreen )
    }
    function onActionTriggered()
    {
      if( window_notices.snackbarAction !== null )
        window_notices.snackbarAction.run()
    }
  }

  function showWaiting( waiting )
  {
    if( window_notices.clock() - waiting.since <= window_notices.waitingLimitMsecs )
      window_notices.showSnackbar( waiting.text, waiting.msecs, waiting.sessionId, waiting.screen, waiting.action )
  }

  /**
   * What a window that goes still owes the person, for takeOver() of the one that stays: the question with no answer yet,
   * and the line nobody has seen. **Never answered for them, never dropped**: the questions come one at a time, and one
   * left without an answer would hold every later one, in any chat, and its file with it. "Open this file?" goes with its
   * window: nothing waits for it.
   */
  function handOver()
  {
    const held = { question: null, waiting: window_notices.waitingSnackbar }
    window_notices.waitingSnackbar = null
    if( same_file_dialog.actionId.length > 0 )
    {
      held.question = { actionId: same_file_dialog.actionId, chatId: same_file_dialog.chatId, chatName: same_file_dialog.chatName, fileNames: same_file_dialog.fileNames }
      same_file_dialog.actionId = ""
      same_file_dialog.close() // no answer: it is asked again elsewhere
    }
    return held
  }

  function takeOver( held )
  {
    if( held.question )
      window_notices.askSameFile( held.question.actionId, held.question.chatId, held.question.chatName, held.question.fileNames )
    if( !held.waiting )
      return
    if( !window_notices.covered )
      window_notices.showWaiting( held.waiting )
    else if( window_notices.waitingSnackbar === null || window_notices.waitingSnackbar.since < held.waiting.since )
      window_notices.waitingSnackbar = held.waiting
  }

  /**
   * The one way onto the snackbar, with its display time: a plugin notice stays longer than a toast.
   * session_id (optional) names the plugin session a notice is about: withdrawSessionSnackbar() takes it back.
   * screen (optional) is what a tap on it opens, by its showScreen() name.
   * action (optional), { text, run }, is a button under the line, as Android's Snackbar has: it takes the keyboard's
   * focus while the snackbar is up, as a small question would, and Escape closes it.
   */
  function showSnackbar( text, msecs, session_id, screen, action )
  {
    if( window_notices.covered )
    {
      window_notices.waitingSnackbar = { text: text, msecs: msecs, sessionId: session_id || "", screen: screen || "", action: action || null, since: window_notices.clock() }
      return
    }
    window_notices.snackbarSessionId = session_id || ""
    window_notices.snackbarScreen = screen || ""
    window_notices.snackbarAction = action || null
    if( window_notices.overAView )
    {
      systemBanner.show( text, window_notices.snackbarAction !== null ? window_notices.snackbarAction.text : "", msecs, theme.textPrimaryColor, theme.backgroundColor )
      return // the banner says itself to a screen reader
    }
    notification_label.text = text
    notification_timer.interval = msecs
    notification_popup.open()
    notification_timer.restart()
    notification_label.Accessible.announce( text, Accessible.Polite ) // the focus stays where it is: said, not only shown
  }

  // A session's notice goes once its screen is seen: the game says it itself, and the snackbar over its screen would hide a
  // phone's native web view for the rest of its time. Any other text stays.
  function withdrawSessionSnackbar( session_id )
  {
    if( window_notices.waitingSnackbar !== null && window_notices.waitingSnackbar.sessionId === session_id )
      window_notices.waitingSnackbar = null
    if( systemBanner.shown && window_notices.snackbarSessionId === session_id )
      systemBanner.hide()
    if( notification_popup.opened && window_notices.snackbarSessionId === session_id )
    {
      notification_timer.stop()
      notification_popup.close()
    }
  }

  // The one place a peer's file or link waits for the person, from attachmentOpener: "runnable" (it runs or installs),
  // "network" (on another computer) or "store" (an invitation's address to get an app). Only a yes opens it.
  function askBeforeOpening( kind, target, details )
  {
    open_confirm_dialog.openKind = kind
    open_confirm_dialog.target = target
    open_confirm_dialog.details = details
    open_confirm_dialog.open()
  }

  function answerSameFile( cancel_previous )
  {
    const action_id = same_file_dialog.actionId
    same_file_dialog.actionId = "" // answered: a window closed while the dialog fades asks nothing again
    if( action_id.length > 0 )
      fileTransferController.answerSameFileQuestion( action_id, same_file_dialog.chatId, cancel_previous )
  }

  function askSameFile( action_id, chat_id, chat_name, file_names )
  {
    same_file_dialog.actionId = action_id
    same_file_dialog.chatId = chat_id
    same_file_dialog.chatName = chat_name
    same_file_dialog.fileNames = file_names
    same_file_dialog.open()
  }

  // The same file again in one chat while the earlier send has not arrived: the person chooses which one to cancel.
  // Cancel, Escape and a tap outside keep the earlier send: nothing already on its way is lost by accident.
  ConfirmDialog
  {
    id: same_file_dialog
    objectName: "sameFileDialog"
    property string actionId: "" // empty: no question waits
    property var chatId: 0
    property string chatName: ""
    property var fileNames: []
    anchors.centerIn: parent
    width: Math.min( window_notices.width * 0.9, 360 )
    //: The question's title: %1 the person or the group, the name first.
    heading: qsTranslate( "Shell", "%1 - File already sent" ).arg( same_file_dialog.chatName )
    cancelText: qsTranslate( "Shell", "No, cancel this one" )
    actions: ConfirmAction
    {
      destructive: true
      //: Sends this one and cancels the earlier send.
      text: qsTranslate( "Shell", "Yes, cancel the previous one" )
      onTriggered: window_notices.answerSameFile( true )
    }
    onRejected: window_notices.answerSameFile( false )

    Label
    {
      objectName: "sameFileQuestionText"
      width: parent.width
      wrapMode: Text.Wrap
      textFormat: Text.PlainText // a file's name may hold anything
      //: %1 the person or the group, %2 the file's name (several, separated by commas, when the same action holds several).
      text: qsTranslate( "Shell", "You have already sent \"%2\" to %1 and it has not arrived yet. Send it again?" ).arg( same_file_dialog.chatName ).arg( same_file_dialog.fileNames.join( ", " ) )
    }
  }

  // Before a peer's file or link is opened (askBeforeOpening()): the title names what, the body why to think twice.
  ConfirmDialog
  {
    id: open_confirm_dialog
    objectName: "openConfirmDialog"
    property string openKind // askBeforeOpening()'s: never ConfirmDialog's own kind, its icon
    property string target
    property var details: ( {} )
    anchors.centerIn: parent
    width: Math.min( window_notices.width * 0.9, 360 )
    //: %1 is the file's name, or the other computer's, or the web site's.
    heading: open_confirm_dialog.openKind === "runnable" ? qsTranslate( "Shell", "%1 - Open file?" ).arg( open_confirm_dialog.details.fileName || "" )
             : open_confirm_dialog.openKind === "network" ? qsTranslate( "Shell", "%1 - Open link?" ).arg( open_confirm_dialog.details.host || "" )
             : qsTranslate( "Shell", "%1 - Open in browser?" ).arg( open_confirm_dialog.details.host || "" )
    actions: ConfirmAction
    {
      //: A button: the verb.
      text: qsTranslate( "Shell", "Open" )
      onTriggered: attachmentOpener.openConfirmed( open_confirm_dialog.openKind, open_confirm_dialog.target )
    }

    PlainLabel
    {
      id: open_confirm_body
      width: open_confirm_dialog.availableWidth
      wrapMode: Text.WordWrap
      text: open_confirm_dialog.openKind === "runnable"
            //: %1 is who sent the file.
            ? qsTranslate( "Shell", "This file can run programs on your computer. Open it only if you trust %1." ).arg( open_confirm_dialog.details.sender || "" )
            : open_confirm_dialog.openKind === "network"
              //: %1 is the other computer's name.
              ? qsTranslate( "Shell", "This link points to another computer (%1). Opening it may send your sign-in to that computer." ).arg( open_confirm_dialog.details.host || "" )
              //: %1 is who sent the invitation, %2 the app it is for.
              : qsTranslate( "Shell", "%1 sent this link to get %2." ).arg( open_confirm_dialog.details.sender || "" ).arg( open_confirm_dialog.details.plugin || "" )
    }
  }

  // Inverted surface (dark on light, light on dark) -- the one snackbar
  // convention that reads as "transient system message" in both themes.
  Popup
  {
    id: notification_popup
    x: ( window_notices.width - width ) / 2
    // In the band under a game's lent web view, at its bottom: 8 above the edge, or the safe area where it is larger -- the
    // band's own gap below. Else above what stands at the window's bottom, or the safe area.
    y: window_notices.gameNoticeClearance > 0
       ? window_notices.height - height - ( window_notices.edgeClearance > 0 ? window_notices.edgeClearance + 8 : Math.max( 8, window_notices.safeBottom ) )
       : window_notices.height - height - ( window_notices.bottomClearance > 0 ? window_notices.bottomClearance + 12 : 24 + window_notices.safeBottom )
    width: Math.min( window_notices.width * 0.9, 360 )
    modal: false
    // With a button, the keyboard reaches it: the snackbar takes the focus as a small question would, and gives it back.
    focus: window_notices.snackbarAction !== null
    closePolicy: window_notices.snackbarAction !== null ? Popup.CloseOnEscape : Popup.NoAutoClose
    padding: 12
    // Each side too: FluentWinUI3's Popup sets the four itself, which padding alone does not override.
    leftPadding: padding
    rightPadding: padding
    topPadding: padding
    bottomPadding: padding

    background: Rectangle
    {
      color: theme.textPrimaryColor
      radius: theme.chipRadius
    }

    // The content item, not a child anchored to fill it: the popup takes its
    // height from the text's own, measured at the width it wraps to, so a
    // text that wraps to a second line is shown whole. The button, when
    // there is one, under the line on its trailing side, anchored there.
    // **Deliberately an Item whose height is a binding**, never a Column:
    // a Column sizes itself and places its children only at its next
    // polish, so right after open() the popup was as short as its padding
    // and the button at the top -- a click on the line fell outside it
    // under a style that opens at once (Fusion, Basic). Never a row either,
    // whose wrapped Label would read its own height back.
    contentItem: Item
    {
      implicitHeight: notification_label.implicitHeight + ( notification_action.visible ? 8 + notification_action.implicitHeight : 0 )

      Label
      {
        id: notification_label
        objectName: "snackbarText"
        textFormat: Text.PlainText
        width: parent.width
        color: theme.backgroundColor
        wrapMode: Text.WordWrap
        // Two lines at most in a game's band, cut with "...": a third would reach the game's view and hide it.
        maximumLineCount: window_notices.gameNoticeClearance > 0 ? 2 : undefined
        elide: Text.ElideRight

        // A notice that names a place: a tap goes there (the same place has its own way in, the snackbar only shortens it).
        TapHandler
        {
          enabled: window_notices.snackbarScreen.length > 0
          onTapped:
          {
            const screen = window_notices.snackbarScreen
            notification_timer.stop()
            notification_popup.close()
            window_notices.screenRequested( screen )
          }
        }
      }

      ActionButton
      {
        id: notification_action
        objectName: "snackbarAction"
        anchors.top: notification_label.bottom
        anchors.topMargin: 8
        anchors.right: parent.right
        visible: window_notices.snackbarAction !== null
        kind: "filled" // the accent's own fill and word: readable on the snackbar's dark ground and on its light one
        text: window_notices.snackbarAction !== null ? window_notices.snackbarAction.text : ""
        // The keyboard's focus as the snackbar opens (the popup takes it for this button): Enter or Space presses it,
        // Escape closes the line, and the focus goes back where it was.
        focus: visible
        onClicked:
        {
          const action = window_notices.snackbarAction
          notification_timer.stop()
          notification_popup.close()
          if( action !== null )
            action.run()
        }
      }
    }

    Timer
    {
      id: notification_timer
      interval: 3000
      onTriggered: notification_popup.close()
    }

    onClosed: window_notices.snackbarAction = null
  }
}
