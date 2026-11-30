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

#ifndef MM_CHATMESSAGEEDITPAYLOAD_H
#define MM_CHATMESSAGEEDITPAYLOAD_H

#include "ChatMention.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class ChatMessageEditPayload
 * @brief Network payload carried by a Message::Type::ChatMessageEdit message: the sender's new text for a message already delivered.
 *
 * Correlated to the stored ChatMessage by its messageUuid(), as a reaction
 * is. **The editor is never a payload field**: it is the authenticated
 * sender of the wire message, and the receiver applies the edit only when
 * that is the message's own sender. groupUuid() is carried, null for a
 * 1:1 chat, so the receiver can drop an edit naming a chat its sender is
 * not in before it spends a database lookup, and check it against the
 * stored message's chat after.
 *
 * **Its own type, never a ChatMessage sent again**: a message arriving
 * with a uuid already stored leaves the stored row untouched (that is
 * what makes a retry harmless), so an edit could not travel as one.
 * editedAt() orders two edits (last writer wins); a deletion beats any
 * edit, whatever the times.
 */
class ChatMessageEditPayload
{
public:
  /** @brief Constructs an empty network payload. */
  ChatMessageEditPayload() = default;

  /**
   * @brief Constructs the edit of an existing chat message.
   * @param message_uuid The edited message.
   * @param group_uuid The chat the message belongs to; null for a 1:1 chat.
   * @param text The new text.
   * @param edited_at The edit's stamp, on the sender's clock.
   */
  explicit ChatMessageEditPayload( const QUuid& message_uuid, const QUuid& group_uuid, const QString& text, const QDateTime& edited_at );

  /** @brief Returns the edited message. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  /** @brief Returns the chat the message belongs to; null for a 1:1 chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;
  /** @brief Returns the new text. */
  [[nodiscard]] inline const QString& text() const noexcept;
  /** @brief Returns the edit's stamp; never null in a payload that decoded. */
  [[nodiscard]] inline const QDateTime& editedAt() const noexcept;

  /**
   * @brief Who the new text calls with "@Name", as ChatMessagePayload::mentions() carries them for a message.
   *
   * Read from a peer, at most ChatMention::c_maxMentions are kept and one
   * whose range does not fit text() is dropped.
   */
  [[nodiscard]] inline const QList<ChatMention>& mentions() const noexcept;
  /** @brief Sets mentions(). */
  inline void setMentions( const QList<ChatMention>& mentions );

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated, or names no message or no stamp.
   * @return Reconstructed ChatMessageEditPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageEditPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QString m_text;
  QDateTime m_editedAt;
  QList<ChatMention> m_mentions;
};

// Inline Functions

inline const QUuid& ChatMessageEditPayload::messageUuid() const noexcept { return m_messageUuid; }
inline const QUuid& ChatMessageEditPayload::groupUuid() const noexcept { return m_groupUuid; }
inline const QString& ChatMessageEditPayload::text() const noexcept { return m_text; }
inline const QDateTime& ChatMessageEditPayload::editedAt() const noexcept { return m_editedAt; }
inline const QList<ChatMention>& ChatMessageEditPayload::mentions() const noexcept { return m_mentions; }
inline void ChatMessageEditPayload::setMentions( const QList<ChatMention>& mentions ) { m_mentions = mentions; }

Q_DECLARE_METATYPE( ChatMessageEditPayload )

#endif // MM_CHATMESSAGEEDITPAYLOAD_H
