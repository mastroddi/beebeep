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

#ifndef MM_CHATMESSAGEREACTIONPAYLOAD_H
#define MM_CHATMESSAGEREACTIONPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @class ChatMessageReactionPayload
 * @brief Network payload carried by a Message::Type::ChatMessageReaction message.
 *
 * Correlated to an existing ChatMessage by its own already-globally-unique
 * messageUuid(), the same way ChatMessageReceiptPayload is (see that
 * class's own comment on why no generic correlation id exists). The
 * reactor is **never a payload field**: it is always the authenticated
 * sender of the wire message itself, so a peer cannot claim a reaction on
 * someone else's behalf.
 *
 * groupUuid() is carried even though messageUuid() alone identifies the
 * message: it lets the receiver run the exact same
 * Core::resolveIncomingChatId() membership check TypingIndicator already
 * uses *before* spending a database lookup on the message -- a reaction
 * from a user who is not (or no longer) a member of that chat is dropped
 * at the door, never applied. Null for a 1:1 chat, like every other
 * chat-scoped payload.
 *
 * An empty emoji() means "remove my reaction" -- one payload/two intents
 * rather than a separate removal type, since the only difference is
 * whether there is an emoji to store.
 */
class ChatMessageReactionPayload
{
public:
  /** @brief Constructs an empty network payload. */
  ChatMessageReactionPayload() = default;

  /**
   * @brief Constructs a network payload reacting to (or un-reacting from) an existing chat message.
   * @param message_uuid The ChatMessage this reaction refers to.
   * @param group_uuid The chat the message belongs to; null for a 1:1 chat.
   * @param emoji The reaction, or an empty string to remove the sender's own reaction.
   * @param timestamp When the reaction was made; null if not set.
   */
  explicit ChatMessageReactionPayload( const QUuid& message_uuid, const QUuid& group_uuid, const QString& emoji, const QDateTime& timestamp = QDateTime() );

  /** @brief Returns the ChatMessage this reaction refers to. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;

  /** @brief Sets the ChatMessage this reaction refers to. */
  inline void setMessageUuid( const QUuid& uuid ) noexcept;

  /** @brief Returns the chat the message belongs to; null for a 1:1 chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;

  /** @brief Sets the chat the message belongs to. */
  inline void setGroupUuid( const QUuid& uuid ) noexcept;

  /** @brief Returns the reaction; empty means removal. */
  [[nodiscard]] inline const QString& emoji() const noexcept;

  /** @brief Sets the reaction; pass an empty string for a removal. */
  inline void setEmoji( const QString& emoji );

  /** @brief Checks whether this payload removes the sender's own reaction rather than setting one. */
  [[nodiscard]] inline bool isRemoval() const noexcept;

  /** @brief Returns when the reaction was made; null if not set. */
  [[nodiscard]] inline const QDateTime& timestamp() const noexcept;

  /** @brief Sets when the reaction was made. */
  inline void setTimestamp( const QDateTime& timestamp ) noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed, of an unsupported version, or carries an emoji ChatMessageReaction::isValidEmoji() refuses (an empty one is fine -- a removal).
   * @return Reconstructed ChatMessageReactionPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageReactionPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QString m_emoji;
  QDateTime m_timestamp;
};

// Inline Functions

inline const QUuid& ChatMessageReactionPayload::messageUuid() const noexcept { return m_messageUuid; }
inline void ChatMessageReactionPayload::setMessageUuid( const QUuid& uuid ) noexcept { m_messageUuid = uuid; }

inline const QUuid& ChatMessageReactionPayload::groupUuid() const noexcept { return m_groupUuid; }
inline void ChatMessageReactionPayload::setGroupUuid( const QUuid& uuid ) noexcept { m_groupUuid = uuid; }

inline const QString& ChatMessageReactionPayload::emoji() const noexcept { return m_emoji; }
inline void ChatMessageReactionPayload::setEmoji( const QString& emoji ) { m_emoji = emoji; }
inline bool ChatMessageReactionPayload::isRemoval() const noexcept { return m_emoji.isEmpty(); }

inline const QDateTime& ChatMessageReactionPayload::timestamp() const noexcept { return m_timestamp; }
inline void ChatMessageReactionPayload::setTimestamp( const QDateTime& timestamp ) noexcept { m_timestamp = timestamp; }

Q_DECLARE_METATYPE( ChatMessageReactionPayload )

#endif // MM_CHATMESSAGEREACTIONPAYLOAD_H
