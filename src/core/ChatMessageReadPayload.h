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

#ifndef MM_CHATMESSAGEREADPAYLOAD_H
#define MM_CHATMESSAGEREADPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatMessageReadPayload
 * @brief Network payload carried by a Message::Type::ChatMessageRead message: "these specific messages of yours are now Read".
 *
 * **Deliberately a list of explicit message ids, not a timestamp
 * cutoff**: BeeBEEP is serverless, so there is no authority reconciling
 * clocks or arrival order between peers -- a cutoff's correctness
 * quietly depended on both sides agreeing what a message's timestamp
 * means relative to others, an assumption that can fail. An explicit id
 * has no such dependency: a message is Read because its own id was
 * named, never inferred from time. `messageUuids()` empty means "every
 * currently-unread message in this chat is Read" (the "mark all" case);
 * non-empty names exactly those messages and no others.
 *
 * Sent two ways, producing byte-identical wire traffic either time:
 * spontaneously by `Core::onChatMessagesMarkedRead()` right after a
 * whole chat is marked read (or `Core::markMessageRead()`'s own
 * per-sender accumulator flush), or in direct answer to a
 * `Message::Type::ChatMessageReadRequest` (see
 * `Core::onChatMessageReadRequestReceived()`) -- the receiving side
 * (`Core::onChatMessageReadReceived()`) handles both identically.
 */
class ChatMessageReadPayload
{
public:
  /** @brief Constructs an empty network payload. */
  /** @brief The most message uuids one payload carries, read and written: a longer list leaves as several payloads (inPieces()). */
  static constexpr int c_maxMessageUuids = 4096;

  ChatMessageReadPayload() = default;

  /**
   * @brief Constructs a network payload reporting specific messages as Read.
   * @param chat_uuid The chat this applies to; null means the sender's own private chat with the recipient.
   * @param message_uuids The messages now Read; empty means every currently-unread message in this chat.
   */
  explicit ChatMessageReadPayload( const QUuid& chat_uuid, const QList<QUuid>& message_uuids );

  /**
   * @brief Returns the chat this applies to.
   * @return Const reference to the chat QUuid; null means the sender's own private chat with the recipient, the same convention ChatMessagePayload::groupUuid() already uses.
   */
  [[nodiscard]] inline const QUuid& chatUuid() const noexcept;

  /**
   * @brief Sets the chat this applies to.
   * @param uuid Chat QUuid; null for a private chat.
   */
  inline void setChatUuid( const QUuid& uuid ) noexcept;

  /**
   * @brief Returns the messages now Read.
   * @return Const reference to the id list; empty means every currently-unread message in this chat.
   */
  [[nodiscard]] inline const QList<QUuid>& messageUuids() const noexcept;

  /**
   * @brief Sets the messages now Read.
   * @param message_uuids Id list; empty for "every currently-unread message in this chat".
   */
  inline void setMessageUuids( const QList<QUuid>& message_uuids ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed: truncated, or a count above c_maxMessageUuids or above what the bytes left hold.
   * @return Reconstructed ChatMessageReadPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageReadPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief message_uuids for chat_uuid as payloads of at most c_maxMessageUuids each, in order: the one way a list of any length is sent.
   * @return One payload for an empty list, as the empty list means; one per c_maxMessageUuids otherwise.
   */
  [[nodiscard]] static QList<ChatMessageReadPayload> inPieces( const QUuid& chat_uuid, const QList<QUuid>& message_uuids );

private:
  QUuid m_chatUuid;
  QList<QUuid> m_messageUuids;
};

// Inline Functions

inline const QUuid& ChatMessageReadPayload::chatUuid() const noexcept { return m_chatUuid; }
inline void ChatMessageReadPayload::setChatUuid( const QUuid& uuid ) noexcept { m_chatUuid = uuid; }

inline const QList<QUuid>& ChatMessageReadPayload::messageUuids() const noexcept { return m_messageUuids; }
inline void ChatMessageReadPayload::setMessageUuids( const QList<QUuid>& message_uuids ) noexcept { m_messageUuids = message_uuids; }

Q_DECLARE_METATYPE( ChatMessageReadPayload )

#endif // MM_CHATMESSAGEREADPAYLOAD_H
