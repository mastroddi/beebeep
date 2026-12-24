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

// One column of a tab (TabPane.qml): a StackView of screens that stays
// where it is whatever the window does -- a layout change moves the
// columns, never a screen between two stacks, so a screen keeps its text,
// its cursor, its focus and whatever is pushed over it. A screen reaches it
// as its own StackView.view and assumes only what is here: back(),
// showDetail(), openConversation(), shown, rootHasBack, readableWidth,
// besideDetail, detailRoot, listHeaderHeight, besideList, ownWindow,
// pageHeaderHeight and detailHeaderHeight -- never its width, which column it is in, or a
// Shell id. A list opens what it opens
// with showDetail(), never push(): where it lands is the pane's business
// (the right column of a tab that splits, over the list otherwise).
//
// **Seen is not Active**: a stack in a tab not on screen keeps its current
// item Active. What acts on being looked at (a chat's read marks and its
// notifications) reads `shown` too -- a screen is seen while it is the
// current item of a shown stack.
StackView
{
  id: screen_stack

  // While a page slides, what leaves stays in its column: never over the list or the side bar beside it. **Not at rest**,
  // where it would cut a focus ring or a shadow at the column's edge.
  clip: screen_stack.busy

  /** On screen: its tab is the one shown and its column is not covered by the right one. */
  property bool shown: false
  /** The root screen has somewhere to go back to: a right column over the list, on a narrow window. */
  property bool rootHasBack: false
  /** The chat that has a Back at the root even beside the list: it was opened from another tab, and goes back there. */
  property var rootBackChatId: undefined
  /**
   * How wide a page's cards may grow: a screen's content column (and a
   * list screen's list) takes at most this much, centred, so a form never
   * stretches across a wide window. Set by the pane; the conversation alone
   * ignores it and takes the whole column.
   */
  property real readableWidth: Number.POSITIVE_INFINITY
  /** This is a tab's list with the right column beside it (a split tab on a wide window): what the list would say while empty, that column may say instead. */
  property bool besideDetail: false
  /** Beside the right column (besideDetail): the screen at that column's root, null while it holds nothing -- what a list lights as open. */
  property Item detailRoot: null
  /**
   * A list's header height, when that header is its title alone: written by
   * the list into its stack, read by every page header of the right column
   * beside it (besideList) so the two bottom lines are one line. 0: no such list.
   */
  property real listHeaderHeight: 0
  /** This is a tab's right column with the list beside it (a split tab on a wide window): its pages' headers take listHeaderHeight. */
  property bool besideList: false
  /** This is a chat's own window (ChatWindow.qml), never a column of the main one: the way out of the chat is back to the main window. */
  property bool ownWindow: false
  /**
   * The header height the page at this right column's root needs on its
   * own (the conversation's), written by that page: the list beside it
   * reads it back (detailHeaderHeight), so the two lines stay one whichever
   * title is taller. 0: none written.
   */
  property real pageHeaderHeight: 0
  /** Beside the right column (besideDetail): its root page's own header height, pageHeaderHeight; the least a list's title part takes. 0: none. */
  property real detailHeaderHeight: 0
  /**
   * The pages of this stack that keep clear of the window's bottom edge themselves (a PinnedActionBar's page, registered by its
   * bar): with a page's own `ownsBottomEdge: true` (the conversation's composer, a session's screen) what ownsBottomEdge() reads.
   */
  property var bottomEdgeOwners: []

  /**
   * @brief Whether page draws to the window's bottom edge and keeps its content clear of the system's bar itself.
   *
   * Every other page is given the edge's inset by its pane (TabPane): a page over a phone's list has no tab bar under it, and
   * a list or a form that read no inset of its own ended under Android's navigation bar.
   */
  function ownsBottomEdge( page )
  {
    return page !== null && page !== undefined && ( page.ownsBottomEdge === true || screen_stack.bottomEdgeOwners.indexOf( page ) !== -1 )
  }

  /** back() at the root: the pane decides what that means (a right column closes over the list). */
  signal rootBackRequested()
  /** A screen asked to open a chat; the Shell decides where it opens. */
  signal conversationRequested( var props )
  /** A row clicked with the mouse or a finger, pressed at scene_point, asked for something: the Shell keeps that click's second half. */
  signal doubleClickGuardRequested( point scene_point )
  /** A screen asked for a Settings section (its source relative to Shell.qml, its objectName); the Shell opens it in the Settings tab. */
  signal settingsSectionRequested( string source, string name )
  /** A conversation asked to change place, from the main window to its own or back, its composer with it (ConversationScreen.handOver()). */
  signal placeChangeRequested( Item conversation )
  /** A row asked for its chat in a window of its own. */
  signal ownWindowRequested( var chatId )
  /** A list asked to open one of its pages; the pane decides where it opens. */
  signal detailRequested( url source, var props )

  /** A screen's back: one screen down, or at the root whatever the pane says. */
  function back()
  {
    if( screen_stack.depth > 1 )
      screen_stack.pop()
    else
      screen_stack.rootBackRequested()
  }

  /** What a list opens -- a page, a form, a contact: in the tab's right column, or over the list where the tab does not split. source is resolved by the caller (Qt.resolvedUrl() in its own file). */
  function showDetail( source, props )
  {
    screen_stack.detailRequested( source, props === undefined ? {} : props )
  }

  /** The one "open this chat" entry point the list screens reach as StackView.view. */
  function openConversation( props )
  {
    screen_stack.conversationRequested( props )
  }

  /** After a row's click by the mouse or a finger asked for something: scene_point is where it pressed. */
  function guardDoubleClick( scene_point )
  {
    screen_stack.doubleClickGuardRequested( scene_point )
  }

  /** A Settings section from another tab -- the profile's circles open Privacy's card: source relative to Shell.qml, name its objectName. */
  function openSettingsSection( source, name )
  {
    screen_stack.settingsSectionRequested( source, name )
  }
}
