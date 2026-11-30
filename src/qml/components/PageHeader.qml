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

// A pushed screen's header: back chevron, title (and an optional
// subtitle) left, icon buttons right, on theme.headerColor with a 1px
// divider. ScreenHeader.qml is the tab screens' bigger-titled sibling;
// ConversationScreen.qml keeps its own (avatar + tappable identity
// block). Emits backRequested() rather than popping itself: which
// StackView to pop is the screen's business.
//
// **No Back beside the list, for a section's page only**
// (hidesBackBesideList): a Settings section at the root of the tab's right
// column on a wide window has nothing under it to go back to -- the list
// is beside it, its row lit -- so the chevron goes and the title starts
// where a tab screen's does. **Deliberately not for a form** in the same
// place (Create group, Find or add users, a contact's detail): there the
// chevron is the visible Cancel, and it stays.
//
// **One line with the list's header**: every page of that right column,
// Back or not, a section's or a game's, takes the height the list publishes
// for its header (ScreenStack.listHeaderHeight), so the two bottom lines are
// one line. The header finds its screen by itself (the ancestor its stack
// holds).
Rectangle
{
  id: page_header

  property string title
  property string subtitle
  /** The title and the subtitle centred over the header, as a person's or an album's screen shows them (WhatsApp). */
  property bool centered: false
  /** Right-side controls, typically IconButtons. */
  property alias actions: actions_row.data

  /** False where Back means nothing: a screen in a window of its own, whose window has its own close. */
  property bool hasBack: true
  /**
   * Back carries the messages waiting in every chat, as a chat's own Back does: for a screen one stays on (a mini
   * app's), where the bottom bar and its badge are gone.
   */
  property bool backShowsUnread: false

  /** A section's page (Settings): no Back at the root of a right column beside its list. */
  property bool hidesBackBesideList: false

  /** The screen this header belongs to: the ancestor a StackView holds, found once it is in its stack. */
  property Item screenItem: null
  /** A page of a right column beside its list (ScreenStack.besideList). A plain StackView never is. */
  readonly property bool inColumnBesideList: screenItem !== null && screenItem.StackView.view !== null && screenItem.StackView.view.besideList === true
  /** A section's page at the root of that column. */
  readonly property bool besideList: hidesBackBesideList && inColumnBesideList && screenItem.StackView.index === 0
  readonly property real alignedHeight: inColumnBesideList ? ( screenItem.StackView.view.listHeaderHeight ?? 0 ) : 0

  signal backRequested()

  function findScreen()
  {
    for( let item = page_header.parent; item; item = item.parent )
    {
      if( item.StackView.view )
      {
        page_header.screenItem = item
        return
      }
    }
  }

  // After the push: a screen's children complete before its stack takes it.
  Component.onCompleted: Qt.callLater( page_header.findScreen )

  // Grows by the top safe-area inset when this header is the topmost
  // thing on screen (zero anywhere lower down) -- see ScreenHeader.qml.
  implicitHeight: page_header.alignedHeight > 0
                  ? page_header.alignedHeight
                  : Math.max( title_column.implicitHeight, theme.touchTargetSize ) + 16 + page_header.SafeArea.margins.top
  color: theme.headerColor

  RowLayout
  {
    anchors.fill: parent
    anchors.leftMargin: page_header.besideList || !page_header.hasBack ? 16 : 4
    anchors.rightMargin: 12
    anchors.topMargin: page_header.SafeArea.margins.top
    spacing: 6

    IconButton
    {
      id: back_button
      objectName: "pageBackButton"
      readonly property int unreadCount: page_header.backShowsUnread ? chatListModel.totalUnreadCount : 0
      visible: page_header.hasBack && !page_header.besideList
      name: "back"
      mirrorInRtl: true
      count: unreadCount
      //: A screen's Back with the messages waiting in the chats beside it; %n is how many.
      text: unreadCount > 0 ? qsTr( "Back, %n unread", "", unreadCount ) : qsTr( "Back" )
      onClicked: page_header.backRequested()
    }

    ColumnLayout
    {
      id: title_column
      Layout.fillWidth: true
      // Centred over the whole header, not beside Back: as much room kept on the other side.
      Layout.rightMargin: page_header.centered ? Math.max( 0, ( back_button.visible ? back_button.width : 0 ) - actions_row.implicitWidth ) : 0
      spacing: 1

      PlainLabel
      {
        Layout.fillWidth: true
        text: page_header.title
        horizontalAlignment: page_header.centered ? Text.AlignHCenter : Text.AlignLeft // leading edge: mirrored right-to-left, whatever the text's own script
        elide: Text.ElideRight
        font.bold: true
        font.pointSize: theme.fontSizeBody + 1
        color: theme.textPrimaryColor
      }

      PlainLabel
      {
        Layout.fillWidth: true
        visible: text.length > 0
        text: page_header.subtitle
        horizontalAlignment: page_header.centered ? Text.AlignHCenter : Text.AlignLeft
        // Two lines where the header takes its own height: a subtitle can say a state ("read only") at its end, which a
        // longer translation must not elide; one beside the list, whose header height it shares.
        wrapMode: Text.Wrap
        maximumLineCount: page_header.alignedHeight > 0 ? 1 : 2
        elide: Text.ElideRight
        font.pointSize: theme.fontSizeCaption
        color: theme.textSecondaryColor
      }
    }

    RowLayout
    {
      id: actions_row
      spacing: 0
    }
  }

  Rectangle
  {
    height: 1
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
    color: theme.dividerColor
  }
}
