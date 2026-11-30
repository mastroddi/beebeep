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

#ifndef MM_CHATMESSAGEREADREQUESTPAYLOAD_H
#define MM_CHATMESSAGEREADREQUESTPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatMessageReadRequestPayload
 * @brief Network payload carried by a Message::Type::ChatMessageReadRequest message.
 *
 * Names the specific messages the sender is still waiting to hear
 * about -- its own sent messages, in this chat, not yet marked Read on
 * its side. Deliberately bounded this way rather than a bare "what's your
 * state for this chat" query: since `Message::Type::ChatMessageRead` (see
 * `ChatMessageReadPayload`) answers with explicit ids too, an unscoped
 * request would otherwise force an answer naming every message ever
 * marked Read in the chat's whole history. The asker already knows this
 * list -- it's exactly what `Core::onReadCursorCheckCompleted()` computes
 * to decide whether to send this request at all.
 *
 * Sent by `Core::onReadCursorCheckCompleted()`, one tick after a peer
 * (re)connects, but only when this local user has at least one message to
 * that peer in this chat that isn't yet Read on our side -- closing the
 * gap that `Core::m_pendingDeliveryAcks` is explicitly in-memory-only, so
 * a process restart can otherwise permanently lose any live memory of
 * "I'm still owed a read receipt" for a message sent in an earlier run.
 */
class ChatMessageReadRequestPayload
{
public:
  /** @brief Constructs an empty request, referring to no chat and no messages. */
  /** @brief The most message uuids one payload carries, read and written: a longer list leaves as several payloads (inPieces()). */
  static constexpr int c_maxMessageUuids = 4096;

  ChatMessageReadRequestPayload() = default;

  /**
   * @brief Constructs a request asking whether specific messages are Read.
   * @param chat_uuid The chat being asked about; null means the sender's own private chat with the recipient.
   * @param message_uuids The sender's own messages, in this chat, it is still waiting to hear about.
   */
  explicit ChatMessageReadRequestPayload( const QUuid& chat_uuid, const QList<QUuid>& message_uuids );

  /**
   * @brief Returns the chat being asked about.
   * @return Const reference to the chat QUuid; null means the sender's own private chat with the recipient, the same convention ChatMessagePayload::groupUuid() already uses.
   */
  [[nodiscard]] inline const QUuid& chatUuid() const noexcept;

  /**
   * @brief Returns the messages being asked about.
   * @return Const reference to the id list the sender is still waiting to hear about.
   */
  [[nodiscard]] inline const QList<QUuid>& messageUuids() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed: truncated, or a count above c_maxMessageUuids or above what the bytes left hold.
   * @return Reconstructed ChatMessageReadRequestPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageReadRequestPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /**
   * @brief message_uuids for chat_uuid as payloads of at most c_maxMessageUuids each, in order: the one way a list of any length is sent.
   * @return One payload for an empty list, as the empty list means; one per c_maxMessageUuids otherwise.
   */
  [[nodiscard]] static QList<ChatMessageReadRequestPayload> inPieces( const QUuid& chat_uuid, const QList<QUuid>& message_uuids );

private:
  QUuid m_chatUuid;
  QList<QUuid> m_messageUuids;
};

// Inline Functions

inline const QUuid& ChatMessageReadRequestPayload::chatUuid() const noexcept { return m_chatUuid; }
inline const QList<QUuid>& ChatMessageReadRequestPayload::messageUuids() const noexcept { return m_messageUuids; }

Q_DECLARE_METATYPE( ChatMessageReadRequestPayload )

#endif // MM_CHATMESSAGEREADREQUESTPAYLOAD_H
