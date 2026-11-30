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


#ifndef MM_SMARTDEFAULTCHATPLACEMENT_H
#define MM_SMARTDEFAULTCHATPLACEMENT_H

#include "ChatMessage.h"
#include "DefaultChatPreview.h"

#include <QString>
#include <QUuid>

#include <optional>

/**
 * @class SmartDefaultChatPlacement
 * @brief Where a message sent to BEEP that BEEP does not take is kept: whole in the private chat with its sender, a preview of it in the room.
 *
 * BEEP, the room of whoever is online now, is one short line at a time:
 * at most TextRules::c_maxDefaultChatUtf8Bytes, no file, no voice message,
 * no code. Its own writer never sends anything else, but a BeeBEEP 5 does
 * -- its chat with everyone takes long texts, files and source code -- and
 * what it sends there reaches this side's room. **Nothing is lost and the
 * room stays a room**: the whole message goes to the private chat with its
 * sender, marked as sent to everyone, and the room keeps a preview with a
 * way to it. **The rule is the room's, not the old client's**: Core asks
 * this class for every message received for the room, whoever sent it,
 * and the legacy bridge knows nothing of BEEP.
 *
 * **Deliberately static**: a pure judgement on one message, nothing kept.
 */
class SmartDefaultChatPlacement
{
public:
  /** @brief The most characters of a long text, or of a code, the room's preview shows. */
  static constexpr int c_previewCharacters = 150;

  /**
   * @brief What of a message received for the room the room does not take; nullopt when it stays in the room as it is.
   *
   * In this order: a voice message, any other file, a code, then a text
   * over the room's own limit in bytes. A text within it -- the room's
   * ordinary message -- stays.
   */
  [[nodiscard]] static std::optional<DefaultChatPreview::Kind> kindNotTaken( const ChatMessage& message );

  /**
   * @brief The uuid of the preview row of the message message_uuid: derived from it (UUID v5), the same on every arrival.
   *
   * **One preview per message, across retries and restarts**: a 5.x that
   * sends the same message again finds both rows already stored.
   */
  [[nodiscard]] static QUuid previewUuidFor( const QUuid& message_uuid );

  /**
   * @brief The room's row for whole, kept in the private chat as kind says: the sender, the time, the first characters of its text and the way to it.
   *
   * Written here, never sent (ChatMessage::isWrittenHere()); plain text
   * even for a code -- the preview is a line, never a block.
   */
  [[nodiscard]] static ChatMessage previewOf( const ChatMessage& whole, DefaultChatPreview::Kind kind );

  /** @brief text cut to c_previewCharacters visible characters, "..." (one character) after it when cut. */
  [[nodiscard]] static QString previewText( const QString& text );
};

#endif // MM_SMARTDEFAULTCHATPLACEMENT_H
