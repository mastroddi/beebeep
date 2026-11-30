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

#ifndef MM_CHATPOLLBALLOT_H
#define MM_CHATPOLLBALLOT_H

#include <QDataStream>
#include <QList>
#include <QMetaType>
#include <QUuid>

/**
 * @struct ChatPollBallot
 * @brief One voter's answers as the wire names them: the voter by uuid, never a local VNumber.
 *
 * What a poll's closing carries, voter by voter -- in ChatPollClosePayload
 * and in the poll block of a copy sent after the close. Core translates it
 * to a ChatPollVote at its boundary.
 */
struct ChatPollBallot
{
  /** @brief The most ballots one closing carries: far above any chat's members, a bound on a peer's bytes. */
  static constexpr int c_maxBallots = 4096;

  QUuid voterUuid;
  QList<quint8> answers; /**< Indexes into the poll's answers; never empty in a closing (a vote taken back is no ballot). */

  [[nodiscard]] bool operator==( const ChatPollBallot& other ) const = default;

  /**
   * @brief Writes ballots as a quint16 count, then each: the uuid, a quint8 count and the indexes.
   * @param stream A stream set to Qt_6_0, BigEndian.
   * @param ballots At most c_maxBallots are written.
   */
  static void writeList( QDataStream& stream, const QList<ChatPollBallot>& ballots );

  /**
   * @brief Reads what writeList() wrote; a ballot with a null voter or no answer is skipped, the rest kept.
   * @param stream The stream, positioned at the count.
   * @param ok Set to false on a truncated stream or a count over c_maxBallots.
   * @return The ballots read.
   */
  [[nodiscard]] static QList<ChatPollBallot> readList( QDataStream& stream, bool* ok );
};

Q_DECLARE_METATYPE( ChatPollBallot )

#endif // MM_CHATPOLLBALLOT_H
