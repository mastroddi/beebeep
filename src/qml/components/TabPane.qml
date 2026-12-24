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

// One tab of the Shell: its list (the root screen) in a left column and,
// for a tab that splits, a right column for what the list opens -- side by
// side on a wide window, the right one over the list on a narrow one. Each
// tab keeps its own columns for the whole run, so a tab left and chosen
// again shows what it showed, focus included.
//
// **Nothing moves on a layout change**: the two ScreenStacks stay put and
// the window's width only moves and covers them. The right column slides in
// over the list from the trailing edge (an empty StackView pushes without a
// transition) and back out on Back at its root. Anchors, not explicit x:
// under a right-to-left language LayoutMirroring puts the list on the right
// and the slide comes from the left.
Item
{
  id: tab_pane

  /** The tab's root screen, a resolved url. */
  required property url rootSource
  /** A list and its detail side by side on a wide window; false keeps one column. */
  property bool split: false
  /** The window is two columns wide (Shell.isWide). */
  property bool wide: false
  /** This tab is the one shown. */
  property bool current: false
  /** The left column's width on a wide window. */
  property int masterWidth: 380
  /** The widest a page's cards grow, in either column (ScreenStack.readableWidth): Shell.qml's one number, or the tab's narrower one. */
  property real readableWidth: Number.POSITIVE_INFINITY
  /** The right column's ground and what it says while it holds nothing (wide only). */
  property color detailColor: theme.backgroundColor
  property string placeholderText
  /**
   * A screen of its own in place of the bee and placeholderText, a resolved
   * url: it may say more than one line, and act. Given this pane as its
   * `pane` property when it has one, so it can open a page (showPage()).
   */
  property url placeholderSource
  /**
   * What the right column opens by itself on a wide window while it holds
   * nothing, a resolved url: the first page of a list whose pages are its
   * sections (Settings), where an empty column would only wait. Empty: the
   * placeholder.
   */
  property url firstDetailSource

  readonly property alias master: master_stack
  readonly property alias detail: detail_stack
  /** A push, a pop or the slide still under way. */
  readonly property bool busy: master_stack.busy || detail_stack.busy || slide_animation.running
  /**
   * Back has something to close in the right column. **Not a first page
   * beside the list** (firstDetailSource on a wide window): it is what the
   * column rests on, as the placeholder is elsewhere, so Back goes on past
   * it (to Chats) instead of emptying the column.
   */
  readonly property bool detailHasBack: detail_stack.depth > 1
                                        || ( detail_stack.depth === 1 && !( tab_pane.wide && tab_pane.firstDetailSource.toString().length > 0 ) )
  /** The right column covers the list: a narrow window with something open in it. */
  readonly property bool detailCovers: tab_pane.split && !tab_pane.wide && detail_stack.depth > 0
  /**
   * The right column covers the list and is not on its way out: false from
   * the first frame of Back's slide, so what stands under the list (the
   * bottom bar) comes back while the column slides away, not after it.
   */
  readonly property bool listCovered: tab_pane.detailCovers && !tab_pane.detailClosing

  signal conversationRequested( var props )
  signal doubleClickGuardRequested( point scene_point )
  /** Back at the right column's root: the Shell decides, a chat opened from another tab going back there. */
  signal detailRootBackRequested()
  /** The chat whose Back at the right column's root goes to another tab (the Shell's word): its arrow shows beside the list too. */
  property var detailRootBackChatId: undefined
  signal settingsSectionRequested( string source, string name )
  signal placeChangeRequested( Item conversation )
  signal ownWindowRequested( var chatId )

  /** The right column is sliding out and empties at the end: what it holds is already gone for the person. */
  readonly property bool detailClosing: slide_animation.running && slide_animation.closing

  function isTypedIn( item, part )
  {
    return !!item && item.inputMethodHints !== undefined && tab_pane.holds( item, part )
  }

  /**
   * What somebody was typing in stops being typed in, on a touch device: a
   * page opened from a search, or another tab, and the field, covered or
   * beside it, would keep the keyboard open and take every letter unseen.
   * The focus goes to the pane itself, where a letter does nothing: the list
   * would take it for the start of a search. What was typed stays. A
   * computer's focus goes on as it does: to the composer, or back to the row.
   */
  function closeKeyboardOf( part )
  {
    if( !formFactor.isTouch )
      return
    // Or the keyboard would open by itself when the tab is shown again. Asked by itself: a tab's button pressed has the
    // focus already when its page changes.
    if( tab_pane.isTypedIn( tab_pane.lastFocus, part ) )
      tab_pane.lastFocus = null
    const window = tab_pane.Window.window
    if( window && tab_pane.isTypedIn( window.activeFocusItem, part ) )
      tab_pane.forceActiveFocus()
  }

  /**
   * Replaces whatever the right column holds with source; on a narrow window the column slides in over the list.
   *
   * **A column on its way out counts as empty**: its slide would otherwise go on and clear the new page too.
   */
  function openInDetail( source, props )
  {
    tab_pane.closeKeyboardOf( master_stack )
    if( tab_pane.detailClosing )
    {
      slide_animation.stop()
      detail_stack.clear( StackView.Immediate )
    }
    const was_empty = detail_stack.depth === 0
    const item = was_empty ? detail_stack.push( source, props, StackView.Immediate )
                           : detail_stack.replace( null, source, props, StackView.Immediate )
    if( was_empty && !tab_pane.wide )
      tab_pane.slide( true )
    return item
  }

  /** source pushed over what the right column holds, or opened in it when it holds nothing. */
  function pushInDetail( source, props )
  {
    return detail_stack.depth === 0 || tab_pane.detailClosing ? tab_pane.openInDetail( source, props ) : detail_stack.push( source, props )
  }

  /** What the list opens (ScreenStack.showDetail()): the right column on a tab that splits, over the list on one that does not. */
  function showPage( source, props )
  {
    if( tab_pane.split )
      return tab_pane.openInDetail( source, props )
    tab_pane.closeKeyboardOf( master_stack )
    return master_stack.push( source, props )
  }

  /**
   * The tab chosen again: back to its list -- the right column closed over
   * it on a narrow window; on a wide one popped to its first screen, so the
   * chat or page open beside the list stays.
   */
  function goToRoot()
  {
    if( master_stack.depth > 1 )
      master_stack.pop( null )
    if( tab_pane.wide )
    {
      if( detail_stack.depth > 1 )
        detail_stack.pop( null )
    }
    else
    {
      tab_pane.closeDetail()
    }
  }

  /** Empties the right column: back to the list on a narrow window (sliding out), to the placeholder on a wide one. */
  function closeDetail()
  {
    if( detail_stack.depth === 0 )
      return
    if( tab_pane.wide )
      detail_stack.clear( StackView.Immediate )
    else
      tab_pane.slide( false )
  }

  // The right column's slide over the list, along the reading direction.
  function slide( opening )
  {
    const distance = tab_pane.LayoutMirroring.enabled ? -tab_pane.width : tab_pane.width
    slide_animation.stop()
    slide_animation.closing = !opening
    slide_animation.from = opening ? distance : 0
    slide_animation.to = opening ? 0 : distance
    slide_animation.start()
  }

  NumberAnimation
  {
    id: slide_animation
    property bool closing: false
    target: detail_slide
    property: "x"
    duration: 220
    easing.type: Easing.OutCubic
    onFinished:
    {
      if( slide_animation.closing )
      {
        detail_stack.clear( StackView.Immediate )
        // The page had the keyboard and is gone: on a computer the list it
        // covered takes it back, unless a dialog opened meanwhile.
        const focused = tab_pane.Window.window ? tab_pane.Window.window.activeFocusItem : null
        if( tab_pane.current && tab_pane.lastListFocus && !tab_pane.holds( focused, tab_pane.Overlay.overlay ) && !formFactor.isTouch )
          tab_pane.lastListFocus.forceActiveFocus()
      }
      detail_slide.x = 0
    }
  }

  // The focus the tab had when it was left, given back when it is shown again.
  property Item lastFocus: null
  /** The same, among the left column's screens alone. */
  property Item lastListFocus: null

  function holds( item, within = tab_pane )
  {
    for( let parent_item = item; parent_item; parent_item = parent_item.parent )
    {
      if( parent_item === within )
        return true
    }
    return false
  }

  Connections
  {
    target: tab_pane.Window.window
    function onActiveFocusItemChanged()
    {
      const item = tab_pane.Window.window.activeFocusItem
      if( !tab_pane.current || !item || !tab_pane.holds( item ) )
        return
      tab_pane.lastFocus = item
      if( tab_pane.holds( item, master_stack ) )
        tab_pane.lastListFocus = item
    }
  }

  // The first page, on a wide window with nothing open beside the list.
  function openFirstDetail()
  {
    if( tab_pane.split && tab_pane.wide && detail_stack.depth === 0 && tab_pane.firstDetailSource.toString().length > 0 )
      tab_pane.openInDetail( tab_pane.firstDetailSource, {} )
  }

  onWideChanged: tab_pane.openFirstDetail()

  // Pushed once the pane is complete, not as initialItem: a pane made after
  // the Shell (a tab's first visit) would read its rootSource too early there.
  Component.onCompleted:
  {
    master_stack.push( tab_pane.rootSource, {}, StackView.Immediate )
    tab_pane.openFirstDetail()
  }

  onCurrentChanged:
  {
    if( tab_pane.current )
      tab_pane.giveFocusBack()
    else
      tab_pane.closeKeyboardOf( tab_pane )
  }

  // Given back only when nothing inside the tab took the focus meanwhile: a
  // chat opened from another tab (Users) shows this one and focuses its new
  // composer in the same moment, and the old focus must not steal it back.
  // Never to a page sliding out, which is about to go.
  function giveFocusBack()
  {
    if( !tab_pane.lastFocus )
      return
    Qt.callLater( function() // after the tab button's own click focus
    {
      const window = tab_pane.Window.window
      if( !tab_pane.current || ( window && window.activeFocusItem && tab_pane.holds( window.activeFocusItem ) ) )
        return
      if( tab_pane.lastFocus && tab_pane.lastFocus.visible && !slide_animation.running )
        tab_pane.lastFocus.forceActiveFocus()
    } )
  }

  ScreenStack
  {
    id: master_stack
    anchors.left: parent.left
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    width: tab_pane.split && tab_pane.wide ? tab_pane.masterWidth : tab_pane.width
    // Under the right column only once it has slid fully over it.
    visible: !tab_pane.detailCovers || slide_animation.running
    shown: tab_pane.current && !tab_pane.detailCovers
    readableWidth: tab_pane.readableWidth
    detailHeaderHeight: tab_pane.split && tab_pane.wide ? detail_stack.pageHeaderHeight : 0
    besideDetail: tab_pane.split && tab_pane.wide
    detailRoot: detail_stack.root
    onConversationRequested: function( props ) { tab_pane.conversationRequested( props ) }
    onDoubleClickGuardRequested: function( scene_point ) { tab_pane.doubleClickGuardRequested( scene_point ) }
    onSettingsSectionRequested: function( source, name ) { tab_pane.settingsSectionRequested( source, name ) }
    onPlaceChangeRequested: function( conversation ) { tab_pane.placeChangeRequested( conversation ) }
    onOwnWindowRequested: function( chatId ) { tab_pane.ownWindowRequested( chatId ) }
    onDetailRequested: function( source, props ) { tab_pane.showPage( source, props ) }
  }

  Rectangle
  {
    id: divider
    visible: tab_pane.split && tab_pane.wide
    anchors.left: master_stack.right
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    width: visible ? 1 : 0
    color: theme.dividerColor
  }

  // The right column: on its own ground, the placeholder while it holds nothing.
  Item
  {
    id: detail_column
    visible: tab_pane.split && ( tab_pane.wide || detail_stack.depth > 0 )
    anchors.left: tab_pane.wide ? divider.right : parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    transform: Translate { id: detail_slide }

    Rectangle
    {
      anchors.fill: parent
      color: tab_pane.detailColor
    }

    Loader
    {
      anchors.fill: parent
      active: tab_pane.split && tab_pane.wide && tab_pane.placeholderSource.toString().length > 0
      visible: detail_stack.depth === 0
      source: tab_pane.placeholderSource
      onLoaded: if( item.hasOwnProperty( "pane" ) ) item.pane = tab_pane
    }

    Column
    {
      anchors.centerIn: parent
      visible: detail_stack.depth === 0 && tab_pane.placeholderText.length > 0 && tab_pane.placeholderSource.toString().length === 0
      spacing: 14
      width: Math.min( parent.width * 0.7, 360 )

      Image
      {
        anchors.horizontalCenter: parent.horizontalCenter
        width: 96
        height: 96
        source: theme.dark ? "qrc:/icons/beebeep-dark.svg" : "qrc:/icons/beebeep.svg"
        sourceSize: Qt.size( 96 * Screen.devicePixelRatio, 96 * Screen.devicePixelRatio )
        fillMode: Image.PreserveAspectFit
        opacity: 0.85
      }

      PlainLabel
      {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: tab_pane.placeholderText
        color: theme.textSecondaryColor
      }
    }

    ScreenStack
    {
      id: detail_stack
      anchors.fill: parent
      // **The one place a page over the list keeps clear of the system's bottom bar**: the tab bar's padding did it for a tab's
      // own pages, and over a phone's list there is none. A page that keeps clear of the edge itself (ScreenStack.ownsBottomEdge())
      // has the whole height. Read on the column, whose bottom edge the margin never moves.
      anchors.bottomMargin: detail_stack.ownsBottomEdge( detail_stack.currentItem ) ? 0 : detail_column.SafeArea.margins.bottom
      shown: tab_pane.current && detail_column.visible
      readableWidth: tab_pane.readableWidth
      rootHasBack: !tab_pane.wide
      listHeaderHeight: tab_pane.wide ? master_stack.listHeaderHeight : 0
      besideList: tab_pane.split && tab_pane.wide
      /** The screen at its root, null while empty; follows a replace at depth 1, which leaves depth as it is. */
      property Item root: null
      onCurrentItemChanged: root = depth > 0 ? get( 0, StackView.DontLoad ) : null
      rootBackChatId: tab_pane.detailRootBackChatId
      onRootBackRequested: tab_pane.detailRootBackRequested()
      onConversationRequested: function( props ) { tab_pane.conversationRequested( props ) }
      onDoubleClickGuardRequested: function( scene_point ) { tab_pane.doubleClickGuardRequested( scene_point ) }
      onSettingsSectionRequested: function( source, name ) { tab_pane.settingsSectionRequested( source, name ) }
      onPlaceChangeRequested: function( conversation ) { tab_pane.placeChangeRequested( conversation ) }
      onOwnWindowRequested: function( chatId ) { tab_pane.ownWindowRequested( chatId ) }
    }
  }
}
