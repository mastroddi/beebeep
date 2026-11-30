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

#ifndef MM_CHATDRAFT_H
#define MM_CHATDRAFT_H

#include <QDateTime>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QUuid>
#include "CoreTypes.h"

/**
 * @struct ChatDraft
 * @brief The composer's unsent text of one chat, and the message it replies to -- what comes back when the chat is opened again.
 *
 * Plain data holder, local, never on the wire. **One per chat**, keyed by
 * this installation's chat id (a peer's user id, a group's id or
 * ID_DEFAULT_CHAT). The text is kept exactly as typed, untrimmed; a text
 * of spaces only is no draft (isEmpty()). **Persisted in its own encrypted
 * table**, chat_drafts: the chat id and the time as columns, the text and
 * the reply target inside the payload -- what someone was writing is
 * theirs alone.
 */
struct ChatDraft
{
  VNumber chatId = ID_INVALID; /**< The chat this draft belongs to. */
  QString text;                /**< The composer's text, as typed. */
  QUuid replyTo;               /**< The message the composer replies to; null when none. */
  QDateTime updatedAt;         /**< When the text last changed (this installation's clock). */

  /** @brief No draft at all: blank text, whatever the reply target -- a reply with nothing typed is not worth keeping. */
  [[nodiscard]] bool isEmpty() const { return text.trimmed().isEmpty(); }
  [[nodiscard]] bool operator==( const ChatDraft& other ) const = default;

  /** @brief The text and the reply target, as the chat_drafts row's encrypted payload holds them. */
  [[nodiscard]] QJsonObject toJsonObject() const;
  /** @brief The text and the reply target from toJsonObject()'s shape; chatId and updatedAt are the row's columns, left to the caller. */
  [[nodiscard]] static ChatDraft fromJsonObject( const QJsonObject& json );
};

Q_DECLARE_METATYPE( ChatDraft )

#endif // MM_CHATDRAFT_H
