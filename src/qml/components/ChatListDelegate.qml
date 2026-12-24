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
import "DateTimeFormat.js" as DateTimeFormat
import "PresenceText.js" as PresenceText

// One row in ChatsScreen.qml's ListView, bound to ChatListModel's roles
// (see src/ui/ChatListModel.h), laid out as: avatar, then a two-line
// column -- title and time on the first line (at the largest text sizes
// the time takes a third line instead), then the preview with its
// leading receipt ticks (own last message) or file glyph, the pin (the
// always-first Default chat) and the unread pill; a chat with a draft
// reads "Draft:" in the accent and the draft's first line instead of
// the last message. Unread rows read heavier: bold title, accent time,
// primary-colored preview. The divider runs under the text column
// only, not under the avatar. Not a reuse of ContactDelegate.qml: a
// chat row has no presence line and a different backing model -- forcing a
// shared delegate across two genuinely different concerns would be the
// wrong kind of reuse.
//
// A private chat says whether its person is there by a mark on the avatar's
// corner (PresenceMark.qml), at any width; the word of a status (Busy,
// In a call, Away) is beside the name too while there is room for both. The
// mark's word is in the tooltip over the avatar and in the description.
//
// A right click, or a long press by touch, asks for the row's context
// menu (contextMenuRequested(), ContextMenu.qml): the list that shows the
// row owns the menu and its entries (archive, mute).
ItemDelegate
{
  id: chat_list_delegate

  /** A right click or a long press at x, y inside the row. */
  signal contextMenuRequested( real x, real y )
  /** Files dropped on the row: its chat opens with them in the strip. */
  signal filesDropped( var urls )

  /**
   * An archived chat says so: the chat list sets it, where only a search
   * finds one and nothing else tells it from the others. Never in the
   * Archive, whose every row is one.
   */
  property bool tellsArchived: false
  readonly property bool showsArchived: chat_list_delegate.tellsArchived && model.isArchived

  readonly property bool hasUnread: model.unreadCount > 0
  /** The chat is out of the main window, in its own: the row keeps its place, and a click brings that window forward. */
  readonly property bool inOwnWindow: chatWindows !== null && chatWindows.openChats.includes( model.chatId )
  // ChatMessage::ReceiptState's own values (docs: Pending 0, Sent 1,
  // Delivered 2, Read 3, Failed 4) -- a double tick from Delivered on,
  // in the accent once Read.
  readonly property bool lastMessageDelivered: model.lastMessageReceiptState >= 2
  readonly property bool lastMessageRead: model.lastMessageReceiptState === 3
  readonly property bool lastMessageFailed: model.lastMessageReceiptState === 4
  // Own messages still waiting to be sent: a clock and their number where
  // the tick is -- also beside a draft, a fact of what was already sent.
  readonly property bool hasWaiting: model.waitingCount > 0 && !model.isDefaultChat
  // The last message, own, not delivered: an exclamation mark in place of
  // the tick, its shape saying it as much as its colour.
  readonly property bool showsNotDelivered: model.lastMessageIsOwn && !model.isDefaultChat && chat_list_delegate.lastMessageFailed
                                            && !chat_list_delegate.hasWaiting && !chat_list_delegate.showsDraft
  // A draft per chat: "Draft:" and its first line stand in for the last
  // message while the chat is not the one being seen. Never moves the row.
  readonly property bool showsDraft: model.hasDraft && model.chatId !== notificationController.currentChatId
  // At the system's largest text sizes the time alone would take a quarter
  // of the row: then the row stacks, title, preview, and the time on a
  // third line of its own. Measured on one line, never on the label laid
  // out (its width depends on this).
  readonly property bool stacked: model.lastMessageText.length > 0 && time_metrics.advanceWidth > chat_list_delegate.width * 0.25
  // The last message on two lines on iOS, as WhatsApp shows it there; one
  // line elsewhere, as on Android and the desktop. Not read-only: a test
  // lays out the iOS row on any platform.
  property int previewLineCount: Qt.platform.os === "ios" ? 2 : 1
  readonly property string timeText: DateTimeFormat.formatChatListTimestamp( model.lastMessageTimestamp, appController.languageLocale )
  readonly property string previewText: chat_list_delegate.showsDraft ? model.draftText
    : model.isDefaultChat ? qsTr( "%n reachable people", "", appController.defaultChatReach )
    : model.lastMessageText

  // The room of whoever is online says whom it writes to: its name alone does not.
  readonly property string shownTitle: model.isDefaultChat ? appController.defaultChatTitleWithAudience : model.title

  /** The person's state in words, whatever the row has room to write: "" offline, and for a group. */
  readonly property string statusWord: !model.isOnline ? "" : model.presence.length > 0 ? PresenceText.word( model.presence ) : qsTr( "Online" )
  /**
   * The status's word has its room beside the whole name: measured on one
   * line each, never on the labels laid out, whose widths depend on it.
   */
  readonly property bool statusWordFits: title_metrics.advanceWidth + 8 + status_metrics.advanceWidth + 8 + ( model.isLegacy ? 40 : 0 )
    + ( chat_list_delegate.stacked || model.lastMessageText.length === 0 ? 0 : 8 + Math.min( time_metrics.advanceWidth, chat_list_delegate.width * 0.3 ) )
    <= chat_list_delegate.width - chat_list_delegate.leftPadding - chat_list_delegate.rightPadding - theme.avatarListSize - 12

  Accessible.name: chat_list_delegate.shownTitle
  Accessible.onPressAction: chat_list_delegate.click() // Qt tells a screen reader that a button can be pressed, never a list's row
  // "Group." first: the glyph tells a group from a person at a glance, and this tells a screen reader.
  // Not BEEP: its own icon and its reach ("5 reachable people") already say what it is.
  //: Said first by a screen reader on a group's row and header, before the rest of what it reads.
  Accessible.description: ( chat_list_delegate.showsArchived ? archived_tag.text + ". " : "" )
                          + ( model.isGroup && !model.isDefaultChat ? qsTr( "Group." ) + " " : "" )
                          + ( chat_list_delegate.statusWord.length > 0 ? chat_list_delegate.statusWord + ". " : "" )
                          + ( chat_list_delegate.inOwnWindow ? qsTr( "In its own window." ) + " " : "" )
                          + ( model.unreadMentionCount > 0 ? qsTr( "You were mentioned." ) + " " : "" )
                          + ( chat_list_delegate.hasWaiting ? qsTr( "%n message(s) waiting to be sent.", "", model.waitingCount ) + " " : "" )
                          + ( chat_list_delegate.showsNotDelivered ? qsTr( "Not delivered." ) + " " : "" )
                          + ( chat_list_delegate.showsDraft ? draft_label.text + " " + chat_list_delegate.previewText : chat_list_delegate.previewText )

  width: ListView.view ? ListView.view.width : implicitWidth
  padding: 0
  topPadding: 10
  bottomPadding: 10
  leftPadding: theme.pageMargin
  rightPadding: theme.pageMargin

  TextMetrics
  {
    id: time_metrics
    text: chat_list_delegate.timeText
    font.pointSize: theme.fontSizeCaption
    font.weight: chat_list_delegate.hasUnread ? Font.DemiBold : Font.Normal
  }

  TextMetrics
  {
    id: title_metrics
    text: chat_list_delegate.shownTitle
    font: title_label.font
  }

  TextMetrics
  {
    id: status_metrics
    text: presence_label.text
    font: presence_label.font
  }

  background: Rectangle
  {
    color: chat_list_delegate.down ? theme.accentSoftColor : theme.surfaceColor

    Rectangle
    {
      height: 1
      anchors.left: parent.left
      anchors.leftMargin: chat_list_delegate.leftPadding + theme.avatarListSize + 12
      anchors.right: parent.right
      anchors.bottom: parent.bottom
      color: theme.dividerColor
    }

    // The keyboard's focus (a tap never gives it), as on the settings rows: the row Enter opens.
    Rectangle
    {
      objectName: "rowFocusRing"
      visible: chat_list_delegate.visualFocus
      anchors.fill: parent
      anchors.margins: 2
      radius: 4
      color: "transparent"
      border.width: 2
      border.color: theme.accentColor
      Accessible.ignored: true
    }
  }

  contentItem: RowLayout
  {
    spacing: 12

    Item
    {
      id: avatar_place
      Layout.preferredWidth: theme.avatarListSize
      Layout.preferredHeight: theme.avatarListSize
      Layout.alignment: Qt.AlignVCenter

      AvatarImage
      {
        anchors.fill: parent
        userId: model.chatId
        avatarVersion: model.avatarVersion
        displayName: model.title
        colorHex: model.colorHex
        initialsOnly: !listPhotos.shown
      }

      PresenceMark
      {
        objectName: "chatRowMark"
        online: model.isOnline
        presence: model.presence
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -2
        anchors.bottomMargin: -2
      }

      HoverHandler { id: avatar_hover }
    }

    ColumnLayout
    {
      Layout.fillWidth: true
      spacing: 3

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 8

        // At most its own width: the "5.x" tag below sits right after the
        // text, and the always-present filler Item after it takes the rest.
        // An over-long title, or any at the system's largest text sizes,
        // wraps to a second line, then elides, and leaves the time its room.
        PlainLabel
        {
          id: title_label
          objectName: "chatRowTitle"
          Layout.fillWidth: true
          // Rounded up: a fractional implicit width came out a pixel short and elided.
          Layout.maximumWidth: Math.ceil( implicitWidth )
          text: chat_list_delegate.shownTitle
          wrapMode: Text.Wrap
          maximumLineCount: 2
          elide: Text.ElideRight
          color: theme.textPrimaryColor
          font.weight: chat_list_delegate.hasUnread ? Font.Bold : Font.DemiBold
        }

        // The chat is in a window of its own: the header's own drawing, small. Its words are the row's description.
        Icon
        {
          objectName: "chatRowOwnWindow"
          visible: chat_list_delegate.inOwnWindow
          name: "window-detach"
          size: 16
          color: theme.textSecondaryColor
          Accessible.ignored: true
        }

        // A private chat's contact Busy, in a call or away: the word after the
        // name, red for the first two, amber for the third (secondary for a
        // status this BeeBEEP cannot name), while the whole name keeps its
        // room. Without it, the mark on the avatar says the same.
        PlainLabel
        {
          id: presence_label
          objectName: "chatRowPresence"
          visible: text.length > 0 && chat_list_delegate.statusWordFits
          text: PresenceText.word( model.presence )
          color: PresenceText.wordColor( model.presence, theme )
          font.pointSize: theme.fontSizeCaption
          Accessible.ignored: true
        }

        // A peer reached through the BeeBEEP 5.x bridge: its "5.x" tag after
        // the title. Never on a group.
        LegacyTag
        {
          visible: model.isLegacy
          personName: model.title
          version: model.legacyVersion
        }

        Item { Layout.fillWidth: true }

        PlainLabel
        {
          // Same "does this chat have any history at all" guard the preview
          // Label below uses -- checking model.lastMessageTimestamp's own
          // truthiness instead would be unreliable here: QML converts an
          // invalid QDateTime to a JS "Invalid Date" object, which is
          // itself truthy, not null/undefined.
          objectName: "chatRowTime"
          visible: model.lastMessageText.length > 0 && !chat_list_delegate.stacked
          // At most 30% of the row's whole width (the delegate's: the line's
          // own width would loop through this one), wrapping beyond: at the
          // system's largest text sizes "Yesterday, 21:27" alone would leave
          // the title a letter.
          Layout.preferredWidth: Math.min( Math.ceil( implicitWidth ), Math.floor( chat_list_delegate.width * 0.3 ) )
          wrapMode: Text.WordWrap
          horizontalAlignment: Text.AlignRight
          text: chat_list_delegate.timeText
          color: chat_list_delegate.hasUnread ? theme.accentColor : theme.textSecondaryColor
          font.pointSize: theme.fontSizeCaption
          font.weight: chat_list_delegate.hasUnread ? Font.DemiBold : Font.Normal
        }
      }

      RowLayout
      {
        Layout.fillWidth: true
        spacing: 6

        // The preview with its leading glyphs inline, as WhatsApp shows it
        // on iOS: the glyphs sit on the first line, which starts after
        // them, and a second line starts again at the left edge, under them.
        // **Deliberately the first line indented (`lineLaidOut`) and not
        // rich text with its images**: rich text never elides.
        Item
        {
          Layout.fillWidth: true
          implicitWidth: preview_label.indent + preview_label.implicitWidth
          implicitHeight: Math.max( leading_glyphs.shown ? leading_glyphs.height : 0, preview_label.visible ? preview_label.implicitHeight : 0 )

          FontMetrics
          {
            id: preview_metrics
            font: preview_label.font
          }

          // The first line's height: each glyph centred on it, never on the
          // whole preview, which may take two lines.
          Row
          {
            id: leading_glyphs
            objectName: "chatRowLeadingGlyphs"
            // Anchored, never left at x 0: a right-to-left layout mirrors anchors only, and the preview's indent follows them.
            anchors.left: parent.left
            // **Deliberately its children asked, not its width**: a Row whose
            // children all went keeps the width they last took.
            readonly property bool shown: receipt_ticks.visible || waiting_glyph.visible || not_delivered_glyph.visible || attachment_glyph.visible
                                          || draft_label.visible
            height: Math.ceil( preview_metrics.height )
            spacing: 6

            // Receipt ticks for the local user's own last message -- never on
            // the Default chat, whose second line is the online count below
            // and whose broadcast receipts don't add up to one state anyway.
            Icon
            {
              id: receipt_ticks
              anchors.verticalCenter: parent.verticalCenter
              visible: model.lastMessageIsOwn && !model.isDefaultChat && !chat_list_delegate.lastMessageFailed && !chat_list_delegate.showsDraft
                       && !chat_list_delegate.hasWaiting
              name: chat_list_delegate.lastMessageDelivered ? "check-double" : "check"
              size: 18
              color: chat_list_delegate.lastMessageRead ? theme.accentColor : theme.textSecondaryColor
            }

            Row
            {
              id: waiting_glyph
              objectName: "chatRowWaiting"
              anchors.verticalCenter: parent.verticalCenter
              visible: chat_list_delegate.hasWaiting
              spacing: 2

              Icon
              {
                anchors.verticalCenter: parent.verticalCenter
                name: "clock"
                size: 16
                color: theme.textSecondaryColor
              }

              PlainLabel
              {
                anchors.verticalCenter: parent.verticalCenter
                text: model.waitingCount
                color: theme.textSecondaryColor
                font.pointSize: theme.fontSizeCaption
              }
            }

            Icon
            {
              id: not_delivered_glyph
              objectName: "chatRowNotDelivered"
              anchors.verticalCenter: parent.verticalCenter
              visible: chat_list_delegate.showsNotDelivered
              name: "alert"
              size: 16
              color: theme.dangerColor
            }

            Icon
            {
              id: attachment_glyph
              anchors.verticalCenter: parent.verticalCenter
              visible: model.lastMessageHasAttachment && !model.isDefaultChat && !chat_list_delegate.showsDraft
              name: model.lastMessageIsVoiceMessage ? "mic" : "file"
              size: 16
              color: theme.textSecondaryColor
            }

            Label
            {
              id: draft_label
              textFormat: Text.PlainText
              anchors.verticalCenter: parent.verticalCenter
              visible: chat_list_delegate.showsDraft
              text: qsTr( "Draft:" ) // fits: one word; the draft beside it elides
              color: theme.accentColor
              font.pointSize: theme.fontSizeCaption
              font.weight: Font.DemiBold
            }
          }

          // The room's own second line reads how many a BEEP would reach now
          // instead of a last-message preview -- live (appController.
          // defaultChatReach has its own NOTIFY, Core's recipients' rule, the
          // header's same line), and always visible, unlike every other row's
          // preview: "0 reachable people" is itself meaningful state, not the "nothing to
          // show yet" case a fresh CustomGroup's blank preview is. Every
          // other row is absent entirely (not just blank) for a chat with no
          // history yet -- Layout.fillWidth alone would otherwise still
          // reserve/collapse this row's own height for nothing to show.
          PlainLabel
          {
            id: preview_label
            objectName: "chatRowPreview"
            // Where the first line starts: after the leading glyphs, if any.
            readonly property real indent: leading_glyphs.shown ? leading_glyphs.width + 6 : 0
            // **One line: a margin, two: the first line moved** (the
            // Instantiator below), since only the last of two lines elides.
            readonly property bool indentsFirstLine: chat_list_delegate.previewLineCount > 1
            anchors.left: parent.left
            anchors.leftMargin: indentsFirstLine ? 0 : indent
            anchors.right: parent.right
            horizontalAlignment: Text.AlignLeft
            visible: chat_list_delegate.showsDraft || model.isDefaultChat || model.lastMessageText.length > 0
            text: chat_list_delegate.previewText
            wrapMode: chat_list_delegate.previewLineCount > 1 ? Text.Wrap : Text.NoWrap
            maximumLineCount: chat_list_delegate.previewLineCount
            elide: Text.ElideRight
            color: chat_list_delegate.hasUnread && !chat_list_delegate.showsDraft ? theme.textPrimaryColor : theme.textSecondaryColor
            font.pointSize: theme.fontSizeCaption
            // The lines are laid out once per text and width: a new indent
            // alone would leave the first line where it was.
            onIndentChanged: forceLayout()

            // **Deliberately made only for two lines**: a Text with a
            // lineLaidOut handler connected never elides, even one doing
            // nothing; on one line the margin above does the indent.
            Instantiator
            {
              active: preview_label.indentsFirstLine
              onObjectAdded: preview_label.forceLayout()
              onObjectRemoved: preview_label.forceLayout()

              Connections
              {
                target: preview_label
                function onLineLaidOut( line )
                {
                  if( line.number === 0 )
                  {
                    // Right to left the glyphs are at the right end: the line keeps its start and ends before them.
                    line.x = preview_label.LayoutMirroring.enabled ? 0 : preview_label.indent
                    line.width -= preview_label.indent
                  }
                }
              }
            }

          }
        }

        // Found by a search, and not in the list without it: at most half the row, the preview gives way.
        RowTag
        {
          id: archived_tag
          objectName: "chatRowArchived"
          visible: chat_list_delegate.showsArchived
          availableWidth: chat_list_delegate.width / 2
          //: On a chat that a search found: it is in the Archive.
          text: qsTr( "Archived" )
        }

        // A muted chat: its notifications are held, its unread count and
        // its place in the list are not.
        Icon
        {
          visible: model.isMuted
          name: "bell-off"
          size: 16
          color: theme.textSecondaryColor
        }

        // The Default chat is the one pinned row -- the pin says so
        // where the eye expects it.
        Icon
        {
          visible: model.isDefaultChat
          name: "pin"
          size: 16
          color: theme.textSecondaryColor
        }

        // Unread messages that mention me: an "@" in the accent beside the
        // badge, told by its sign as well as by its colour.
        Label
        {
          objectName: "unreadMentionMark"
          textFormat: Text.PlainText
          visible: model.unreadMentionCount > 0
          text: "@"
          font.bold: true
          color: theme.accentColor
          Accessible.ignored: true // the row's description says it
        }

        UnreadBadge
        {
          objectName: "chatRowUnread"
          count: model.unreadCount
        }
      }

      // The stacked row's third line: the time, under the preview.
      PlainLabel
      {
        objectName: "chatRowTimeBelow"
        visible: chat_list_delegate.stacked
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: chat_list_delegate.timeText
        color: chat_list_delegate.hasUnread ? theme.accentColor : theme.textSecondaryColor
        font.pointSize: theme.fontSizeCaption
        font.weight: chat_list_delegate.hasUnread ? Font.DemiBold : Font.Normal
      }
    }
  }

  // The mark's word, over the avatar.
  PlainToolTip
  {
    objectName: "chatRowStatusToolTip"
    parent: avatar_place
    x: avatar_place.LayoutMirroring.enabled ? avatar_place.width - width : 0
    visible: avatar_hover.hovered && plainText.length > 0
    delay: 600
    plainText: chat_list_delegate.statusWord
    margins: theme.popupEdgeMargin
  }

  // Files dropped on the row open that chat with them in its strip, waiting for Send (FileDropArea.qml).
  FileDropArea
  {
    anchors.fill: parent
    compact: true
    chatId: model.chatId
    chatTitle: model.title
    onFilesDropped: ( urls ) => chat_list_delegate.filesDropped( urls )
  }

  onPressAndHold: chat_list_delegate.contextMenuRequested( pressX, pressY )

  TapHandler
  {
    acceptedButtons: Qt.RightButton
    // Not a touchscreen's: Qt checks acceptedButtons only on a single-point
    // event, so a finger's tap would open it too (a touch has the long press).
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
    onTapped: function( event_point ) { chat_list_delegate.contextMenuRequested( event_point.position.x, event_point.position.y ) }
  }
}
