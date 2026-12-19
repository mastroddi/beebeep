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

// A notice: an icon, an optional bold title, the text, and optional buttons
// under it (right-aligned, wrapping onto a second line on a narrow phone,
// a button longer than the line folding its own word)
// -- the new network's question on top of Shell.qml (full width), the bars
// at the top of ChatsScreen.qml and the notes on ContactDetailScreen.qml
// (card: rounded, like a SettingsSection). On top of the window, topInset
// carries the safe area it must keep clear.
// Same two color pairs as the E2E key bar in ConversationScreen.qml: info
// or warning; and a third level, critical, worse than a warning: red, the
// octagon "report" icon apart from the warning's triangle (never colour
// alone), for a state that stays until its cause ends ("Your profile is
// open on another device"). Buttons go in the default slot, the primary one first (it
// ends up rightmost).
// **One control for a notice that is only acknowledged**: `acknowledgeable`
// gives it its OK, the notice's own (`acknowledged()`), never an
// ActionButton at the call site -- at least as wide as an outlined
// "Cancel" in the button's own font, so a two-letter word is not a stamp
// beside a notice's text; a longer translation still grows it; on a
// warning notice in the warning words' colour, outline and word.
// **A cross for a bar that has no close of its own** (`closable`): the
// states on top of the window, never beside an OK or a "Not now", which
// close their notice already -- two closes would ask which one to press.
// **On top of the window, never more than half of it**: at the largest text
// sizes the words and the buttons grow past a phone's height and would push
// away the page, its Back and the tab bar. The words then scroll in what the
// buttons leave them, and the buttons in their own half, the primary one in
// sight first. A card scrolls with its page: never held.
Rectangle
{
  id: notice_bar

  property bool warning: false
  /** Worse than a warning: red, the octagon; wins over warning. */
  property bool critical: false
  property bool card: false
  property string iconName: critical ? "critical" : warning ? "alert" : "info"
  property string title
  property string text
  property real topInset: 0
  /** The states folded behind this one, on top of the window: the "+N" chip's N (MoreStatesChip.qml); 0, no chip. */
  property int moreStates: 0
  // Full width bars on a wide window keep their text, and the buttons with
  // it, this wide at most, centred.
  property real contentMaximumWidth: Number.POSITIVE_INFINITY
  default property alias buttons: buttons_flow.data
  /** A choice that goes with the answer (a "Don't show this again" box): under the text, before the buttons in reading and Tab order. */
  property alias options: options_column.data
  /** The notice's one answer is an acknowledgement: its own OK is shown, and pressing it emits acknowledged(). */
  property bool acknowledgeable: false
  /** A cross at the end of the first line: pressing it emits closed(), and the caller hides the bar. */
  property bool closable: false

  /** The OK of an acknowledgeable notice was pressed: the caller closes it. */
  signal acknowledged()
  /** The cross was pressed: the caller closes the bar. */
  signal closed()

  /** On a critical bar, every outlined button in the slot takes criticalTextColor (ActionButton tints its press from it). */
  function tintCriticalButtons()
  {
    if( !notice_bar.critical )
      return
    for( const button of buttons_flow.children )
      if( button !== acknowledge_button && button.outlinedColor !== undefined && button.kind === "outlined" )
        button.outlinedColor = Qt.binding( () => theme.criticalTextColor )
  }

  /**
   * No button in the slot is wider than the row, and one that would be folds its word: a Flow gives each the width it
   * asks for, even past the window's edge. **Deliberately only that one**: a folding word is centred by itself, a
   * fraction of a pixel away from where it stands otherwise, and a word that fits is drawn as it always was.
   * **Never while a button is being created**: its width is asked here, and in a Repeater's bar the theme that width is made of is
   * not there yet.
   */
  function holdButtons()
  {
    for( const button of buttons_flow.children )
    {
      if( button.folds === undefined )
        continue // no ActionButton
      const is_too_wide = () => buttons_flow.width > 0 && button.implicitWidth > buttons_flow.width
      button.folds = Qt.binding( is_too_wide )
      button.width = Qt.binding( () => is_too_wide() ? buttons_flow.width : button.implicitWidth )
    }
  }

  /** One of the bar's two parts: as high as its content, or scrolling what does not fit, the bar of a page shown on a computer. */
  component HeldPart: Flickable
  {
    id: held_part

    required property Item content
    /** The most it may be high: its content past it scrolls. **Never its own height**, which follows the content a pass later. */
    required property real heightLimit
    readonly property bool overflows: content.implicitHeight > heightLimit + 1
    /**
     * The scroll bar's room is taken. **Taken once, never given back by what the content then measures**: a path folded
     * inside itself may need fewer lines in a narrower column than in a wider one, so content that fits beside the bar
     * may not fit without it, and the two would follow each other for ever. Judged again by measureAgain().
     */
    property bool isRoomTaken: false
    /** What the scroll bar takes at the side, so that it never lies on a word or a button. */
    readonly property real barRoom: isRoomTaken ? held_bar.width + 4 : 0

    /** What the content has to fit into, or the content itself, is another: the room is judged from its whole width. */
    function measureAgain()
    {
      isRoomTaken = false
      isRoomTaken = overflows
    }

    onOverflowsChanged: if( overflows ) isRoomTaken = true
    onWidthChanged: measureAgain()
    Component.onCompleted: measureAgain()

    Layout.fillWidth: true
    contentHeight: content.implicitHeight
    interactive: overflows
    clip: overflows
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: PageScrollBar { id: held_bar; flickable: held_part; visible: held_part.overflows }

    // What takes the keyboard's focus out of sight comes into it.
    readonly property Item focused: Window.activeFocusItem
    onFocusedChanged:
    {
      if( !overflows || !focused )
        return
      for( let item = focused; item; item = item.parent )
      {
        if( item !== held_part.contentItem )
          continue
        const top = focused.mapToItem( held_part.contentItem, 0, 0 ).y
        contentY = Math.max( 0, Math.min( top, Math.max( contentY, top + focused.height - height ) ) )
        return
      }
    }
  }

  onCriticalChanged: tintCriticalButtons()
  onTitleChanged: words_view.measureAgain()
  onTextChanged: words_view.measureAgain()
  onHeldHeightChanged:
  {
    words_view.measureAgain()
    buttons_view.measureAgain()
  }
  /** The bar and the buttons declared in it are created. */
  property bool isComplete: false

  Component.onCompleted:
  {
    notice_bar.isComplete = true
    tintCriticalButtons()
    holdButtons()
  }

  /** The height the words and the buttons share, on top of the window: half of it, less the inset, the paddings and the gap between them. */
  readonly property real heldHeight: card || Window.height <= 0 ? Number.POSITIVE_INFINITY
                                     : Math.max( 0, Window.height * 0.5 - topInset - 22 - content_column.spacing )
  /** The buttons' part: whole while it fits beside the words, or in half. */
  readonly property real buttonsHeight: Math.min( buttons_column.implicitHeight, Math.max( heldHeight / 2, heldHeight - words_column.implicitHeight ) )

  Layout.fillWidth: true
  implicitHeight: content_column.implicitHeight + 22 + topInset
  color: critical ? theme.criticalBannerColor : warning ? theme.warningBannerColor : theme.infoBannerColor
  border.color: critical ? theme.criticalBannerBorderColor : warning ? theme.warningBannerBorderColor : theme.infoBannerBorderColor
  border.width: 1
  radius: card ? theme.cardRadius : 0

  ColumnLayout
  {
    id: content_column
    objectName: "noticeBarContent"
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.top: parent.top
    width: Math.min( parent.width - 24, notice_bar.contentMaximumWidth )
    anchors.topMargin: 10 + notice_bar.topInset
    spacing: 10

    RowLayout
    {
      id: text_row
      Layout.fillWidth: true
      spacing: 8

      Icon
      {
        Layout.alignment: Qt.AlignTop
        name: notice_bar.iconName
        size: 18
        color: notice_bar.critical ? theme.criticalTextColor : notice_bar.warning ? theme.warningColor : theme.accentColor
      }

      HeldPart
      {
        id: words_view
        objectName: "noticeBarWords"
        content: words_column
        heightLimit: notice_bar.heldHeight - notice_bar.buttonsHeight
        Layout.preferredHeight: Math.min( words_column.implicitHeight, heightLimit )

        ColumnLayout
        {
          id: words_column
          width: words_view.width - words_view.barRoom
          spacing: 3

          PlainLabel
          {
            Layout.fillWidth: true
            objectName: "noticeBarTitle"
            visible: text.length > 0
            text: notice_bar.title
            font.bold: true
            wrapMode: Text.Wrap // a folder's path is a title too, and has no space to break at
            color: theme.textPrimaryColor
          }

          PlainLabel
          {
            Layout.fillWidth: true
            objectName: "noticeBarText"
            text: notice_bar.text
            wrapMode: Text.Wrap // a path with no space breaks inside itself rather than run off the card
            color: theme.textPrimaryColor
          }
        }
      }

      Loader
      {
        objectName: "moreStatesChipLoader"
        Layout.alignment: Qt.AlignTop
        active: notice_bar.moreStates > 0
        visible: active
        sourceComponent: MoreStatesChip
        {
          objectName: "moreStatesChip"
          count: notice_bar.moreStates
          unfolded: topBars.statesUnfolded
          onClicked: topBars.toggleStates()
        }
      }

      IconButton
      {
        objectName: "noticeBarCloseButton"
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: -12 // its finger-high target over the bar's padding, the icon level with the first line
        visible: notice_bar.closable
        name: "close"
        subtle: true
        color: theme.textPrimaryColor
        //: The cross on a bar on top of the window: hides it until it comes again or the next start. One string for every bar's cross.
        text: qsTranslate( "Shell", "Close" )
        onClicked: notice_bar.closed()
      }
    }

    HeldPart
    {
      id: buttons_view
      objectName: "noticeBarButtons"
      content: buttons_column
      heightLimit: notice_bar.buttonsHeight
      Layout.preferredHeight: notice_bar.buttonsHeight

      ColumnLayout
      {
        id: buttons_column
        width: buttons_view.width - buttons_view.barRoom
        spacing: content_column.spacing

        ColumnLayout
        {
          id: options_column
          Layout.fillWidth: true
          visible: children.length > 0
          spacing: 4
        }

        ButtonFlow
        {
          id: buttons_flow
          Layout.fillWidth: true
          visible: children.length > 0
          spacing: 8
          // **On a critical bar every outlined button is red**, the caller's too: its words, outline and pressed
          // tint in criticalTextColor, set here once rather than at each call site.
          onChildrenChanged:
          {
            notice_bar.tintCriticalButtons()
            if( notice_bar.isComplete )
              Qt.callLater( notice_bar.holdButtons )
          }

          ActionButton
          {
            id: acknowledge_button
            objectName: "noticeOkButton"
            visible: notice_bar.acknowledgeable
            // One string for every notice's OK, the Shell's.
            text: qsTranslate( "Shell", "OK" )
            // A warning notice's own words' colour, not the accent's blue on its amber: 5:1 light, 6.9:1 dark on the bar.
            outlinedColor: notice_bar.critical ? theme.criticalTextColor : notice_bar.warning ? theme.warningTextColor : theme.accentColor
            implicitWidth: Math.max( theme.touchTargetSize,
                                     Math.ceil( Math.max( implicitContentWidth, cancel_width.advanceWidth ) ) + leftPadding + rightPadding )
            onClicked: notice_bar.acknowledged()

            // **Deliberately the English word, never translated**: a measure of width, the same in every language.
            TextMetrics
            {
              id: cancel_width
              font: acknowledge_button.font
              text: "Cancel"
            }
          }
        }
      }
    }
  }
}
