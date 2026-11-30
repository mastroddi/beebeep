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

#ifndef MM_CHATMESSAGEDELETEPAYLOAD_H
#define MM_CHATMESSAGEDELETEPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatMessageDeletePayload
 * @brief Network payload carried by a Message::Type::ChatMessageDelete message: the sender deletes a message already delivered, for everyone.
 *
 * The same shape and the same rules as ChatMessageEditPayload: correlated
 * by messageUuid(), the deleter the authenticated sender of the wire
 * message (who must be the message's own sender), groupUuid() null for a
 * 1:1 chat. **A deletion beats any edit**, whatever the stamps, and a
 * repeated one changes nothing.
 */
class ChatMessageDeletePayload
{
public:
  /** @brief Constructs an empty network payload. */
  ChatMessageDeletePayload() = default;

  /**
   * @brief Constructs the deletion of an existing chat message.
   * @param message_uuid The deleted message.
   * @param group_uuid The chat the message belongs to; null for a 1:1 chat.
   * @param deleted_at The deletion's stamp, on the sender's clock.
   */
  explicit ChatMessageDeletePayload( const QUuid& message_uuid, const QUuid& group_uuid, const QDateTime& deleted_at );

  /** @brief Returns the deleted message. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  /** @brief Returns the chat the message belongs to; null for a 1:1 chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;
  /** @brief Returns the deletion's stamp; never null in a payload that decoded. */
  [[nodiscard]] inline const QDateTime& deletedAt() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated, or names no message or no stamp.
   * @return Reconstructed ChatMessageDeletePayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageDeletePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QDateTime m_deletedAt;
};

// Inline Functions

inline const QUuid& ChatMessageDeletePayload::messageUuid() const noexcept { return m_messageUuid; }
inline const QUuid& ChatMessageDeletePayload::groupUuid() const noexcept { return m_groupUuid; }
inline const QDateTime& ChatMessageDeletePayload::deletedAt() const noexcept { return m_deletedAt; }

Q_DECLARE_METATYPE( ChatMessageDeletePayload )

#endif // MM_CHATMESSAGEDELETEPAYLOAD_H
