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

#ifndef MM_CHATPOLLCLOSEPAYLOAD_H
#define MM_CHATPOLLCLOSEPAYLOAD_H

#include "ChatPollBallot.h"
#include "ChatPollElector.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @class ChatPollClosePayload
 * @brief Network payload carried by a Message::Type::ChatPollClose message: the poll's author closes it, with the final count.
 *
 * **The closing carries the author's own count**, every voter and their
 * answers as the author's installation holds them, and every copy takes it
 * as final -- whatever votes it held, in whatever order they and the
 * closing arrived. Only the poll's own sender may close it (the receiver
 * checks the link's authenticated sender against the stored message's).
 * Owed and acknowledged like an edit (ChatMessageChangeAck, kind Close).
 *
 * **The record**: everyone who could vote at the closing, by uuid and name
 * (ChatPollElector), so every copy keeps the result as it was; a poll closed
 * by a copy that held none says so (recordKnown() false).
 */
class ChatPollClosePayload
{
public:
  /** @brief Constructs an empty network payload. */
  ChatPollClosePayload() = default;

  /**
   * @brief Constructs the closing of one poll.
   * @param message_uuid The poll's message.
   * @param group_uuid Its chat; null for a private chat.
   * @param closed_at The closing's stamp, on the author's clock.
   * @param ballots The final count.
   * @param electors The record: everyone who could vote at the closing, voters and absentees, with their names then.
   * @param record_known False only for a poll closed before the record, sent again.
   */
  explicit ChatPollClosePayload( const QUuid& message_uuid, const QUuid& group_uuid, const QDateTime& closed_at, const QList<ChatPollBallot>& ballots,
                                 const QList<ChatPollElector>& electors = {}, bool record_known = false );

  /** @brief Returns the poll's message. */
  [[nodiscard]] inline const QUuid& messageUuid() const noexcept;
  /** @brief Returns the poll's chat; null for a private chat. */
  [[nodiscard]] inline const QUuid& groupUuid() const noexcept;
  /** @brief Returns the closing's stamp. */
  [[nodiscard]] inline const QDateTime& closedAt() const noexcept;
  /** @brief Returns the final count. */
  [[nodiscard]] inline const QList<ChatPollBallot>& ballots() const noexcept;
  /** @brief Returns the record: everyone who could vote at the closing; empty when not known. */
  [[nodiscard]] inline const QList<ChatPollElector>& electors() const noexcept;
  /** @brief True when the closing carries its record. */
  [[nodiscard]] inline bool recordKnown() const noexcept;

  /**
   * @brief Serializes this payload into a binary network format.
   * @return Versioned binary representation, suitable for Message::setData().
   */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Deserializes a payload previously produced by toByteArray().
   * @param bytes Binary buffer, typically from Message::data().
   * @param ok Optional output flag set to false if the buffer is truncated, names no message or carries no stamp.
   * @return Reconstructed ChatPollClosePayload; default-constructed on failure.
   */
  [[nodiscard]] static ChatPollClosePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  QUuid m_messageUuid;
  QUuid m_groupUuid;
  QDateTime m_closedAt;
  QList<ChatPollBallot> m_ballots;
  QList<ChatPollElector> m_electors;
  bool m_recordKnown = false;
};

// Inline Functions

inline const QUuid& ChatPollClosePayload::messageUuid() const noexcept { return m_messageUuid; }
inline const QUuid& ChatPollClosePayload::groupUuid() const noexcept { return m_groupUuid; }
inline const QDateTime& ChatPollClosePayload::closedAt() const noexcept { return m_closedAt; }
inline const QList<ChatPollBallot>& ChatPollClosePayload::ballots() const noexcept { return m_ballots; }
inline const QList<ChatPollElector>& ChatPollClosePayload::electors() const noexcept { return m_electors; }
inline bool ChatPollClosePayload::recordKnown() const noexcept { return m_recordKnown; }

Q_DECLARE_METATYPE( ChatPollClosePayload )

#endif // MM_CHATPOLLCLOSEPAYLOAD_H
