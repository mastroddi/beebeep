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

#ifndef MM_CHATMESSAGECHANGEACKPAYLOAD_H
#define MM_CHATMESSAGECHANGEACKPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatMessageChangeAckPayload
 * @brief Network payload carried by a Message::Type::ChatMessageChangeAck message: "your edit, deletion, vote or poll closing of this message is applied here".
 *
 * **A change is done when its recipient says so, not at the socket**
 * (unlike a reaction): the sender promised "deleted for everyone", so its
 * copy of the change stays owed -- re-queued at start, retried -- until
 * this answer comes. Sent also for a change already applied (a repeated
 * one is acknowledged again, never applied again), one beaten by a later
 * change, and one naming a message this installation does not hold (it
 * was deleted here by its user): in each case there is nothing left to
 * wait for. kind() and stamp() name the change answered, so an answer to
 * an older edit never settles a newer one.
 */
class ChatMessageChangeAckPayload
{
public:
  /**
   * @enum Kind
   * @brief Which change is acknowledged. Explicit values, only ever appended.
   */
  enum class Kind : quint8
  {
    Edit = 0,   /**< A Message::Type::ChatMessageEdit. */
    Delete = 1, /**< A Message::Type::ChatMessageDelete. */
    Vote = 2,   /**< A Message::Type::ChatPollVote: sent once the receiver holds the poll, whether the vote counted or not. */
    Close = 3,  /**< A Message::Type::ChatPollClose. */
    NumKinds    /**< Sentinel: also what a kind this reader does not know reads as -- nothing it can settle. */
  };

  /** @brief Constructs an empty network payload. */
  ChatMessageChangeAckPayload() = default;

  /**
   * @brief Constructs the acknowledgment of one change.
   * @param message_uuid The changed message.
   * @param kind Which change.
   * @param stamp The change's own stamp (its editedAt, deletedAt, the vote's timestamp or the closing's closedAt), as received.
   */
  explicit ChatMessageChangeAckPayload( const QUuid& message_uuid, Kind kind, const QDateTime& stamp );

  /** @brief Returns the changed message. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  /** @brief Returns which change is acknowledged; Kind::NumKinds for one this reader does not know. */
  [[nodiscard]] inline Kind kind() const noexcept;
  /** @brief Returns the acknowledged change's own stamp. */
  [[nodiscard]] inline const QDateTime& stamp() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated or names no message; an unknown kind is no failure.
   * @return Reconstructed ChatMessageChangeAckPayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatMessageChangeAckPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  Kind m_kind{ Kind::NumKinds };
  QDateTime m_stamp;
};

// Inline Functions

inline const QUuid& ChatMessageChangeAckPayload::messageUuid() const noexcept { return m_messageUuid; }
inline ChatMessageChangeAckPayload::Kind ChatMessageChangeAckPayload::kind() const noexcept { return m_kind; }
inline const QDateTime& ChatMessageChangeAckPayload::stamp() const noexcept { return m_stamp; }

Q_DECLARE_METATYPE( ChatMessageChangeAckPayload )

#endif // MM_CHATMESSAGECHANGEACKPAYLOAD_H
