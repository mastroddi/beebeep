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

#ifndef MM_CHATPOLLVOTEPAYLOAD_H
#define MM_CHATPOLLVOTEPAYLOAD_H

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatPollVotePayload
 * @brief Network payload carried by a Message::Type::ChatPollVote message: the sender's own vote on one poll.
 *
 * **The voter is never a payload field**: it is the authenticated sender
 * of the wire message, so nobody votes in someone else's name (the
 * reactions' rule). groupUuid() lets the receiver check membership before
 * it spends a database lookup on the poll; null for a private chat.
 *
 * **Owed until acknowledged**, unlike a reaction: the receiver answers
 * with a ChatMessageChangeAck of kind Vote only once it holds the poll, so
 * a vote that overtook its own poll is sent again until it lands.
 */
class ChatPollVotePayload
{
public:
  /** @brief Constructs an empty network payload. */
  ChatPollVotePayload() = default;

  /**
   * @brief Constructs one vote.
   * @param message_uuid The poll's message.
   * @param group_uuid Its chat; null for a private chat.
   * @param answers The indexes chosen; empty takes the vote back.
   * @param timestamp The vote's stamp (LastWriterStamp).
   */
  explicit ChatPollVotePayload( const QUuid& message_uuid, const QUuid& group_uuid, const QList<quint8>& answers, const QDateTime& timestamp );

  /** @brief Returns the poll's message. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  /** @brief Returns the poll's chat; null for a private chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;
  /** @brief Returns the indexes chosen, as sent; empty for a vote taken back. */
  [[nodiscard]] inline const QList<quint8>& answers() const noexcept;
  /** @brief Returns the vote's stamp. */
  [[nodiscard]] inline const QDateTime& timestamp() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated, names no message or carries no stamp.
   * @return Reconstructed ChatPollVotePayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatPollVotePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QList<quint8> m_answers;
  QDateTime m_timestamp;
};

// Inline Functions

inline const QUuid& ChatPollVotePayload::messageUuid() const noexcept { return m_messageUuid; }
inline const QUuid& ChatPollVotePayload::groupUuid() const noexcept { return m_groupUuid; }
inline const QList<quint8>& ChatPollVotePayload::answers() const noexcept { return m_answers; }
inline const QDateTime& ChatPollVotePayload::timestamp() const noexcept { return m_timestamp; }

Q_DECLARE_METATYPE( ChatPollVotePayload )

#endif // MM_CHATPOLLVOTEPAYLOAD_H
