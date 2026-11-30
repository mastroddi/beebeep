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

#ifndef MM_CHATPOLLBLOCK_H
#define MM_CHATPOLLBLOCK_H

#include "ChatPollBallot.h"
#include "ChatPollElector.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QStringList>
#include <QUuid>

/**
 * @struct ChatPollBlock
 * @brief The poll as a ChatMessagePayload carries it: the answers, the switch, and once closed the closing with its count.
 *
 * Plain data holder with its own wire form; fewer than two answers is "no
 * poll". **Never the open poll's votes**: a vote travels on its own
 * (ChatPollVotePayload); only a copy sent after the close carries the
 * author's final count, so a member who gets the poll late gets it closed.
 *
 * **Its holders** (format 2): who the author sent the poll to, as uuids,
 * so that every copy knows its electorate (ChatPoll::holderUuids()). A
 * format-1 block has none (holdersKnown false), and a format-1 reader
 * leaves them as trailing bytes.
 *
 * **Its record** (format 2, a closed copy only): every member of the
 * electorate at the closing by uuid and name, voters and absentees alike
 * (ChatPollElector), so a copy that arrives closed keeps the result as it
 * was.
 *
 * **Its own format byte**: the chat payload carries the block as one
 * length-prefixed byte array, so its fields grow here without another
 * chat payload format.
 *
 * **The limits a reader keeps are wider than the author's**: how many
 * answers and how long each is the sender's rule (SmartPollRules), which a
 * later build may widen; a reader refuses only what no poll could be
 * (c_maxAnswers, c_maxAnswerLength), so a newer poll still shows here.
 */
struct ChatPollBlock
{
  /** @brief The most answers a reader takes: above any author's limit, at most 255 so that a quint8 names each. */
  static constexpr int c_maxAnswers = 32;
  /** @brief The most visible characters an answer keeps on reading. */
  static constexpr int c_maxAnswerLength = 256;

  QStringList answers;
  bool multipleAnswers = false;
  QDateTime closedAt;               /**< Invalid while the poll is open. */
  QList<ChatPollBallot> ballots;    /**< The author's final count; empty while open. */
  QList<QUuid> holders;             /**< Who the author sent the poll to (format 2), the author never among them. */
  bool holdersKnown = false;        /**< True when the block names its holders, even an empty list: false in format 1, and for a poll stored before its holders. */
  QList<ChatPollElector> electors;  /**< The closed poll's record (format 2): everyone who could vote at the closing, voters and absentees; empty while open. */
  bool recordKnown = false;         /**< True when a closed block carries its record. */

  [[nodiscard]] bool isValid() const noexcept { return answers.size() >= 2; }
  [[nodiscard]] bool operator==( const ChatPollBlock& other ) const = default;

  /** @brief The block's wire form, its own format byte first. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief A block from toByteArray()'s bytes -- a peer's, so every answer is cleaned (TextRules::cleanSingleLine()).
   *
   * Fails on a truncated stream, a format below the first, fewer than two
   * answers or more than c_maxAnswers; a later format's trailing bytes are
   * ignored.
   */
  [[nodiscard]] static ChatPollBlock fromByteArray( const QByteArray& bytes, bool* ok = nullptr );
};

Q_DECLARE_METATYPE( ChatPollBlock )

#endif // MM_CHATPOLLBLOCK_H
