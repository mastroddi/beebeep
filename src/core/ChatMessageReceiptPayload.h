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

#ifndef MM_CHATMESSAGERECEIPTPAYLOAD_H
#define MM_CHATMESSAGERECEIPTPAYLOAD_H

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatMessageReceiptPayload
 * @brief Network payload carried by a Message::Type::ChatMessageReceipt message: the delivery of one or more chat messages.
 *
 * Correlated to existing ChatMessages purely by their own
 * already-globally-unique message uuids; by design there is no generic
 * Message-level correlation id. Core::postDeliveryReceipt() is the one
 * place that sends one, the moment a ChatMessage is accepted; every
 * receipt for one recipient falling due in the same turn of the event
 * loop shares a frame -- a peer back to 50 waiting messages gets one
 * frame, not fifty -- and none waits longer. Core::onChatMessageReceiptReceived()
 * applies each uuid to whichever ChatMessage the sender is still tracking
 * as awaiting acknowledgment (see Core::m_pendingDeliveryAcks). A Read
 * acknowledgment is a batch cursor, not a per-uuid correlation: see
 * ChatMessageReadPayload (Message::Type::ChatMessageRead).
 *
 * Format 1: version | quint16 count | count x QUuid. **The count is
 * untrusted**: read by hand and refused at 0, above c_maxMessageUuids or
 * past the bytes left, before any list exists; the list is then reserved
 * to that checked count at most and filled one uuid at a time.
 *
 * Deliberately scoped to ChatMessage receipts alone, not a generic
 * cross-message-kind acknowledgment payload: a file transfer's ack needs
 * its own transfer-scoped key and fields (FileChunkAckPayload).
 */
class ChatMessageReceiptPayload
{
public:
  /** @brief The most message uuids one payload carries: a longer batch is several payloads, in order (16 B each, 4 KB at most). */
  static constexpr int c_maxMessageUuids = 256;

  /** @brief Constructs an empty network payload; it never decodes (a receipt names at least one message). */
  ChatMessageReceiptPayload() = default;

  /**
   * @brief Constructs a network payload acknowledging one chat message.
   * @param message_uuid The ChatMessage this receipt refers to.
   */
  explicit ChatMessageReceiptPayload( const QUuid& message_uuid );

  /**
   * @brief Constructs a network payload acknowledging several chat messages.
   * @param message_uuids The ChatMessages delivered, at most c_maxMessageUuids: the caller splits a longer batch.
   */
  explicit ChatMessageReceiptPayload( QList<QUuid> message_uuids );

  /**
   * @brief Returns the ChatMessages this receipt acknowledges, in the order written.
   * @return Const reference to the uuids.
   */
  [[nodiscard]] inline const QList<QUuid>& messageUuids() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   *
   * Writes at most c_maxMessageUuids uuids: a longer list is the caller's
   * error (asserted), never a payload no reader takes.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is malformed: truncated, a count of 0, above c_maxMessageUuids or past its end.
   * @return Reconstructed ChatMessageReceiptPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageReceiptPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QList<QUuid> m_messageUuids;
};


inline const QList<QUuid>& ChatMessageReceiptPayload::messageUuids() const noexcept { return m_messageUuids; }

Q_DECLARE_METATYPE( ChatMessageReceiptPayload )

#endif // MM_CHATMESSAGERECEIPTPAYLOAD_H
