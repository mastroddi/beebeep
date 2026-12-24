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

// The long-press/right-click sheet for one message bubble: a floating pill
// of quick reactions above the bubble and a two-page context menu below
// it, WhatsApp-style, in ONE Popup so the two always flip together (bubble
// near the top edge: pill below the bubble; near the bottom edge: menu
// above it). A Popup, not a bare QQC2 Menu: a Menu cannot host a pill
// above itself, nor keep the bubble itself visible between the two. Its
// entries are CardMenuItem's, the header menus' own, so the two look one.
//
// Positioned in Overlay.overlay coordinates: the caller passes the
// bubble's own rect mapped to the overlay (anchorRect) and which side it
// hugs (anchorHugsRight -> right-aligned: an own bubble, or a received one
// under a right-to-left layout), then calls open(). The bubble
// stays fully visible through the transparent gap between pill and menu;
// no dim, so the message being acted on reads as the focus rather than as
// part of a greyed-out background.
Popup
{
  id: actions_popup

  property rect anchorRect: Qt.rect( 0, 0, 0, 0 )
  property bool anchorHugsRight: false
  property string ownReaction: ""
  property bool isImportant: false
  property bool isPinned: false
  /** False for a message without text (a voice note or a file): Copy and Save as preset message are left out rather than taking "". */
  property bool canCopy: true
  /** True for an own message its sender may still edit (ChatMessageListModel.canEditMessage()): Edit on the first page. */
  property bool canEdit: false
  /** True for a message deleted for everyone: no reactions, only "Delete for me" and Info -- the placeholder holds nothing else. */
  property bool isDeleted: false
  /** A file attachment (not a voice note): Open, as a tap on its card does -- the file, or the dialog saying it is gone. */
  property bool canOpenFile: false
  /** A file whose folder is still there, on a computer: Show folder. */
  property bool canShowFolder: false
  /** A file with a known path, on a computer: Copy path. */
  property bool canCopyPath: false
  /** A file whole on this device, where the system has a share sheet: Share..., the system's own sheet -- never worded as sending to a chat. */
  property bool canShare: false
  /** A file or voice note not on this device yet: Forward stays, dimmed, with the reason. No automatic download: with no server the sender may be offline. */
  property bool forwardWaitsForDownload: false
  /** A poll: never forwarded (it would be a new poll with no votes) nor kept as a preset message. */
  property bool isPoll: false
  /** An own poll still open: Close poll on the first page (ChatMessageListModel.canClosePoll()). */
  property bool canClosePoll: false
  /** Who wrote a row no user did: "stranger" offers "Hide this sender", "venue" "Block this business"; "" neither. */
  property string publicSenderKind: ""

  /** The six quick reactions, fixed; "+" after them opens the full EmojiPicker (reactionPickerRequested()). */
  readonly property var quickReactions: [ "👍", "❤️", "😂", "😮", "😢", "🙏" ]

  /** The pill's own emoji: the quick six, plus the own reaction when it is none of them, so it can still be seen and tapped off. */
  readonly property var pillReactions: ownReaction.length > 0 && quickReactions.indexOf( ownReaction ) < 0
    ? quickReactions.concat( [ ownReaction ] )
    : quickReactions

  /** 0 = the everyday page, 1 = the rest; "More" on either swaps to the other. */
  property int page: 0

  signal reactionPicked( string emoji )
  signal reactionPickerRequested()
  signal actionTriggered( string action )

  // Menu pages, data-driven so "More" is one line of code and the split
  // is easy to reshuffle: page 1 the everyday actions, page 2 the rest.
  // Each entry's icon beside its words, as WhatsApp's; an empty one keeps
  // its place, so the words stay in one column.
  readonly property var pages: actions_popup.isDeleted ? [
    [
      { action: "delete", text: qsTr( "Delete for me" ), icon: "trash" },
      { action: "info", text: qsTr( "Info" ), icon: "info" }
    ]
  ] : [
    [
      { action: "reply", text: qsTr( "Reply" ), icon: "reply" },
      { action: "edit", text: qsTr( "Edit" ), icon: "edit" },
      { action: "closePoll", text: qsTr( "Close poll" ), icon: "poll" },
      //: A button: the verb.
      { action: "openFile", text: qsTr( "Open" ), icon: "file" },
      { action: "showFolder", text: qsTr( "Show folder" ), icon: "folder" },
      { action: "share", text: qsTr( "Share…" ), icon: "export" },
      { action: "forward", text: qsTr( "Forward" ), icon: "forward", note: actions_popup.forwardWaitsForDownload ? qsTr( "You can forward it once it has been downloaded." ) : "" },
      { action: "copy", text: qsTr( "Copy" ), icon: "copy" },
      { action: "info", text: qsTr( "Info" ), icon: "info" },
      { action: "important", text: actions_popup.isImportant ? qsTr( "Not important" ) : qsTr( "Important" ), icon: "star" },
      //: A BEEP row's menu, for a stranger over Bluetooth: their BEEPs are hidden until their key changes (a quarter of an hour at most).
      { action: "hideSender", text: qsTr( "Hide this sender for now" ), icon: "eye-off" },
      //: A BEEP row's menu, for an announcement over Bluetooth from a shop, a bar, an office.
      { action: "blockBusiness", text: qsTr( "Block this business" ), icon: "block" },
      { action: "more", text: qsTr( "More" ), icon: "more" }
    ].filter( item => ( item.action !== "copy" || actions_popup.canCopy ) && ( item.action !== "edit" || actions_popup.canEdit )
                      && ( item.action !== "hideSender" || actions_popup.publicSenderKind === "stranger" )
                      && ( item.action !== "blockBusiness" || actions_popup.publicSenderKind === "venue" )
                      && ( item.action !== "openFile" || actions_popup.canOpenFile ) && ( item.action !== "showFolder" || actions_popup.canShowFolder )
                      && ( item.action !== "share" || actions_popup.canShare )
                      && ( item.action !== "forward" || !actions_popup.isPoll ) && ( item.action !== "closePoll" || actions_popup.canClosePoll ) ),
    [
      { action: "select", text: qsTr( "Select" ), icon: "checklist" },
      { action: "pin", text: actions_popup.isPinned ? qsTr( "Unpin" ) : qsTr( "Pin" ), icon: "pin" },
      { action: "savePreset", text: qsTr( "Save as preset message" ), icon: "preset-message" },
      { action: "copyPath", text: qsTr( "Copy path" ), icon: "copy" },
      { action: "delete", text: qsTr( "Delete" ), icon: "trash" },
      { action: "more", text: qsTr( "More" ), icon: "more" }
    ].filter( item => ( item.action !== "savePreset" || ( actions_popup.canCopy && !actions_popup.isPoll ) ) && ( item.action !== "copyPath" || actions_popup.canCopyPath ) )
  ]

  readonly property int gap: 6
  readonly property int edgeMargin: 8
  /** The menu card's padding around its entries. */
  readonly property int menuPadding: 4
  /**
   * As wide as its widest entry ("Salva come messaggio predefinito"), never narrower than a header menu's card, never wider than the
   * window inside its margins -- where an entry still too long is elided.
   */
  readonly property real menuWidth:
  {
    let widest = 0
    for( let i = 0; i < menu_column.children.length; ++i )
      widest = Math.max( widest, menu_column.children[ i ].entryWidth || 0 )
    const window_width = parent ? parent.width : 320
    return Math.min( Math.max( 200, widest + 2 * actions_popup.menuPadding ), window_width - 2 * actions_popup.edgeMargin )
  }

  parent: Overlay.overlay
  modal: false
  dim: false
  focus: true
  closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
  padding: 0
  // Each side too: FluentWinUI3's Popup sets the four itself, which padding alone does not override.
  leftPadding: padding
  rightPadding: padding
  topPadding: padding
  bottomPadding: padding
  background: Item {}

  // Geometry: the popup spans from whichever of pill/menu sits highest to
  // whichever sits lowest; pill_rect/menu_rect then sit at explicit y
  // offsets inside it, leaving the bubble visible through the gap.
  // Recomputed whenever a page swap changes the menu's own height.
  function relayout()
  {
    const overlay_height = parent ? parent.height : 0
    const overlay_width = parent ? parent.width : 0
    const pill_h = pill_rect.height
    const menu_h = menu_rect.height

    let pill_y = actions_popup.anchorRect.y - actions_popup.gap - pill_h
    let menu_y = actions_popup.anchorRect.y + actions_popup.anchorRect.height + actions_popup.gap

    if( pill_y < actions_popup.edgeMargin )
    {
      // No room above: the pill slides in between the bubble and the menu.
      pill_y = actions_popup.anchorRect.y + actions_popup.anchorRect.height + actions_popup.gap
      menu_y = pill_y + pill_h + actions_popup.gap
    }
    if( menu_y + menu_h > overlay_height - actions_popup.edgeMargin )
    {
      // No room below: the menu goes above the bubble, the pill above it
      // (or, if the pill had already moved below, it stays there).
      menu_y = actions_popup.anchorRect.y - actions_popup.gap - menu_h
      if( pill_y < actions_popup.anchorRect.y )
        pill_y = menu_y - actions_popup.gap - pill_h
    }
    // Last resort on a very short window: keep everything on screen even
    // if it now overlaps the bubble.
    const top = Math.max( actions_popup.edgeMargin, Math.min( pill_y, menu_y ) )
    const shift = top - Math.min( pill_y, menu_y )
    pill_y += shift
    menu_y += shift

    const width = Math.max( pill_rect.width, menu_rect.width )
    let x = actions_popup.anchorHugsRight
      ? actions_popup.anchorRect.x + actions_popup.anchorRect.width - width
      : actions_popup.anchorRect.x
    x = Math.max( actions_popup.edgeMargin, Math.min( x, overlay_width - width - actions_popup.edgeMargin ) )

    actions_popup.x = x
    actions_popup.y = top
    actions_popup.width = width
    actions_popup.height = Math.max( pill_y + pill_h, menu_y + menu_h ) - top
    pill_rect.y = pill_y - top
    menu_rect.y = menu_y - top
    pill_rect.x = actions_popup.anchorHugsRight ? width - pill_rect.width : 0
    menu_rect.x = actions_popup.anchorHugsRight ? width - menu_rect.width : 0
  }

  /** The device's keyboard, on screen: a test tells it otherwise. */
  property bool keyboardVisible: Qt.inputMethod.visible

  // **Deliberately no way back for the focus to a field whose keyboard is closed**: a popup gives the focus back as it
  // closes, and a text field opens the keyboard whenever it gets it. A person who had closed it saw it come up again.
  // Called before open(): a Popup notes who has the focus before it says aboutToShow(). An action that goes on to typing
  // asks for the field by itself.
  function leaveFieldWithoutKeyboard()
  {
    const focused = parent ? parent.Window.activeFocusItem : null
    if( formFactor.isTouch && !keyboardVisible && focused && focused.cursorPosition !== undefined )
      focused.focus = false
  }

  onAboutToShow:
  {
    actions_popup.page = 0
    actions_popup.relayout()
  }
  // Not onPageChanged: the Repeater rebuilds menu_column asynchronously,
  // so the menu's own height is still the old page's at that point --
  // the height change itself is the moment the new layout is knowable
  // (caught live on the first manual run: page two left a gap above the
  // bubble instead of hugging it).
  Connections
  {
    target: menu_rect
    function onHeightChanged() { if( actions_popup.visible ) actions_popup.relayout() }
  }

  contentItem: Item
  {
    Rectangle
    {
      id: pill_rect
      visible: !actions_popup.isDeleted // nothing to react to
      width: visible ? pill_row.implicitWidth + 12 : 0
      height: visible ? 44 : 0
      radius: 22
      color: theme.dialogColor
      border.color: theme.dialogBorderColor
      border.width: 1

      Row
      {
        id: pill_row
        anchors.centerIn: parent
        spacing: 2

        Repeater
        {
          model: actions_popup.pillReactions

          delegate: Rectangle
          {
            required property string modelData
            readonly property bool isCurrent: modelData === actions_popup.ownReaction

            width: 36
            height: 36
            radius: 18
            color: isCurrent ? theme.accentSoftColor : "transparent"
            Accessible.role: Accessible.Button
            Accessible.name: isCurrent ? qsTr( "Remove reaction %1" ).arg( modelData ) : qsTr( "React with %1" ).arg( modelData )
            Accessible.onPressAction: { actions_popup.reactionPicked( modelData ); actions_popup.close() }

            PlainText
            {
              anchors.centerIn: parent
              text: parent.modelData
              font.pixelSize: 22
            }

            MouseArea
            {
              anchors.fill: parent
              onClicked:
              {
                actions_popup.reactionPicked( parent.modelData )
                actions_popup.close()
              }
            }
          }
        }

        Rectangle
        {
          width: 36
          height: 36
          radius: 18
          color: more_reactions_mouse.pressed ? theme.accentSoftColor : "transparent"

          Icon
          {
            anchors.centerIn: parent
            name: "plus"
            size: 22
            color: theme.textSecondaryColor
          }

          MouseArea
          {
            id: more_reactions_mouse
            anchors.fill: parent
            onClicked:
            {
              actions_popup.close()
              actions_popup.reactionPickerRequested()
            }
          }
        }
      }
    }

    Rectangle
    {
      id: menu_rect
      width: actions_popup.menuWidth
      height: menu_column.implicitHeight + 8
      radius: theme.cardRadius
      color: theme.dialogColor
      border.color: theme.dialogBorderColor
      border.width: 1

      Column
      {
        id: menu_column
        objectName: "messageActionsMenu"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: actions_popup.menuPadding
        spacing: 0

        Repeater
        {
          model: actions_popup.pages[ actions_popup.page ]

          // An entry drawn as a card menu's (CardMenuItem), so the two menus look one; "More", which swaps the
          // pages, under a line of its own on both, with a sub-menu's chevron.
          delegate: Column
          {
            id: entry_column

            required property var modelData
            readonly property bool isMore: modelData.action === "more"
            /** The entry's own width, its words unelided: a Column's implicit width is its children's set width. */
            readonly property real entryWidth: entry_item.implicitWidth

            width: menu_column.width

            Item
            {
              objectName: "messageActionsSeparator"
              visible: entry_column.isMore
              x: 12
              width: parent.width - 24
              height: 9
              Accessible.ignored: true

              Rectangle
              {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: 1
                color: theme.dividerColor
              }
            }

            CardMenuItem
            {
              id: entry_item
              objectName: "messageActionsEntry"
              width: parent.width
              text: entry_column.modelData.text
              iconName: entry_column.modelData.icon
              destructive: entry_column.modelData.action === "delete" || entry_column.modelData.action === "blockBusiness"
              leadsOn: entry_column.isMore
              note: entry_column.modelData.note || ""
              muted: note.length > 0
              onClicked:
              {
                if( entry_item.muted ) // it says why under its label: the menu stays
                  return
                if( entry_column.isMore )
                {
                  actions_popup.page = actions_popup.page === 0 ? 1 : 0
                  return
                }
                actions_popup.actionTriggered( entry_column.modelData.action )
                actions_popup.close()
              }
            }
          }
        }
      }
    }
  }
}
