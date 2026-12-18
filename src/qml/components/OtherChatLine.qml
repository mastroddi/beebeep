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

// The line on top of an open chat about a message of another one, while
// that chat covers the chat list (one column): the chat's picture, who
// wrote and the message, two lines at most. A press opens that chat. It
// lies over the messages, which never move under the person's eyes, below
// whatever the chat keeps on top (its search, its pinned message).
// notificationController.inChatNotice holds what it says and for how long;
// NotificationController decides whether a message is said here or by the
// system, never by both.
//
// **Deliberately no Tab stop, nor the focus on a press**: it comes and goes
// by itself while the person writes, and Back, with its count, leads to
// the same chat from the keyboard. A screen reader hears it as it comes and
// may press it.
AbstractButton
{
  id: other_chat_line

  /** Shown: the notice has a line and the chat list is not in sight. */
  property bool shown: false

  /** Its chat's row in the list, read as a line comes: the picture and the colour of its initials. */
  property var chat: ( {} )

  objectName: "otherChatLine"
  visible: opacity > 0
  opacity: shown ? 1 : 0
  enabled: shown
  Behavior on opacity { NumberAnimation { duration: theme.reducedMotion ? 0 : 150 } }

  implicitHeight: Math.max( theme.touchTargetSize, line_row.implicitHeight + topPadding + bottomPadding )
  leftPadding: 10
  rightPadding: 10
  topPadding: 8
  bottomPadding: 8
  focusPolicy: Qt.NoFocus
  Accessible.role: Accessible.Button
  Accessible.name: notificationController.inChatNotice.text
  Accessible.onPressAction: other_chat_line.clicked()
  onClicked: notificationController.inChatNotice.open()

  function readChat()
  {
    if( notificationController.inChatNotice.shown )
      other_chat_line.chat = chatListModel.chatAsMap( notificationController.inChatNotice.chatId )
  }
  Component.onCompleted: other_chat_line.readChat()

  Connections
  {
    target: notificationController.inChatNotice
    function onSaid( text )
    {
      Qt.callLater( other_chat_line.readChat ) // the first message of a chat: its row in the list comes right after it
      if( other_chat_line.shown )
        other_chat_line.Accessible.announce( text, Accessible.Polite )
    }
  }

  background: Rectangle
  {
    radius: theme.cardRadius
    color: theme.infoBannerColor
    border.width: 1
    border.color: theme.infoBannerBorderColor
  }

  contentItem: RowLayout
  {
    id: line_row
    spacing: 10

    AvatarImage
    {
      Layout.preferredWidth: 28
      Layout.preferredHeight: 28
      userId: other_chat_line.chat.chatId || 0
      avatarVersion: other_chat_line.chat.avatarVersion || 0
      displayName: other_chat_line.chat.title || ""
      colorHex: other_chat_line.chat.colorHex || ""
      Accessible.ignored: true
    }

    PlainLabel
    {
      objectName: "otherChatLineText"
      Layout.fillWidth: true
      text: notificationController.inChatNotice.text
      color: theme.textPrimaryColor
      wrapMode: Text.Wrap
      maximumLineCount: 2
      elide: Text.ElideRight
      Accessible.ignored: true
    }

    Icon
    {
      name: "chevron-right"
      size: 18
      color: theme.textSecondaryColor
      mirrorInRtl: true
      Accessible.ignored: true
    }
  }

  HoverHandler { cursorShape: Qt.PointingHandCursor }
}
