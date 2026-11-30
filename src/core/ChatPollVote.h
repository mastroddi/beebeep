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

#ifndef MM_CHATPOLLVOTE_H
#define MM_CHATPOLLVOTE_H

#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>

/**
 * @struct ChatPollVote
 * @brief One participant's vote on one poll: the answers chosen, as indexes into ChatPoll::answers.
 *
 * Plain data holder kept inside ChatPoll's own per-voter hash: one entry
 * per voter per poll, last writer wins on timestamp, as a reaction is.
 * **An empty answer list is a vote taken back, and it stays an entry**: a
 * removal erased outright would let an older vote, arriving late through
 * a relay, come back to life; kept with its stamp it beats it.
 *
 * **pendingRecipientIds is only meaningful on the local user's own
 * entry**: who still has to acknowledge this vote -- a vote is owed until
 * its receiver holds the poll and says so, never done at the socket.
 * Persisted in its own outbox rows, never in the message's JSON; always
 * empty on another voter's entry.
 *
 * **name is the closed poll's record**: the voter's display name when the
 * author closed it (ChatPollElector), shown from then on whatever the
 * voter is called later or whether they are still known here; empty on
 * an open poll and on one closed before the record.
 */
struct ChatPollVote
{
  VNumber voterId{ ID_INVALID };
  QList<quint8> answers; /**< Ascending, no repeats; empty for a vote taken back. */
  QDateTime timestamp;   /**< Minted by LastWriterStamp on the voter's clock: compared only with another vote of the same voter. */
  VNumberSet pendingRecipientIds;
  QString name;          /**< The voter's name at the closing; empty while open. */

  /** @brief True for an entry that names a voter. */
  [[nodiscard]] inline bool isValid() const noexcept { return voterId != ID_INVALID; }
  /** @brief True when the voter chose at least one answer: what is counted and shown. */
  [[nodiscard]] inline bool hasAnswers() const noexcept { return !answers.isEmpty(); }
};

Q_DECLARE_METATYPE( ChatPollVote )

#endif // MM_CHATPOLLVOTE_H
