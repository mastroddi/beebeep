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


#ifndef MM_CHATNOTICE_H
#define MM_CHATNOTICE_H

#include "CoreTypes.h"

#include <QDateTime>
#include <QString>
#include <QUuid>

/**
 * @struct ChatNotice
 * @brief One chat message as an OS-level notification shows it: the words a desktop shows, and the parts a phone lays out apart.
 *
 * title and text are exactly what DesktopNotifier::show() is given for the
 * message; a backend that shows a conversation (Android's MessagingStyle)
 * needs the chat's name, the sender and the time apart, so they travel
 * here too. Every word already translated.
 */
struct ChatNotice
{
  QString title;             ///< The desktop's title: the chat's name, or "Laura mentioned you in Sales".
  QString text;              ///< The message's text, or its stand-in ("Photo", "Voice message").
  VNumber chatId = ID_INVALID;
  QUuid messageUuid;
  QString conversationTitle; ///< The chat's name alone: the person in a private chat, the group's name.
  QString senderName;        ///< Who wrote it.
  bool isGroupChat = false;  ///< A group or BEEP: the sender is shown on each line.
  QDateTime sentAt;          ///< When it was written, as the chat shows it.
  bool silent = false;       ///< No sound: BeeBEEP's sound switch off, or a missed call whose ring was heard.

  [[nodiscard]] bool operator==( const ChatNotice& ) const = default;
};

#endif // MM_CHATNOTICE_H
