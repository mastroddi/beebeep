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
#ifndef MM_COMPACTACKQUEUE_H
#define MM_COMPACTACKQUEUE_H

#include <QList>
#include <QUuid>

#include <map>

/**
 * @class CompactAckQueue
 * @brief The ids of compact messages received from each contact, waiting to leave together in one ack.
 *
 * Every message received over a narrow link is acknowledged, a copy that
 * came twice too: its sender waits for the ack to stop resending. An ack
 * is a whole packet whatever it carries, so the ids of one contact wait
 * a moment and leave in one: the first id waits the delay, and a full ack
 * leaves at once (setLimits(): meshAckDelayMsecs, meshAckMaxIds). An id
 * already waiting for that contact is not added twice.
 *
 * **Deliberately at most c_maxIdsPerAck (32) ids**, not the format's 255:
 * a sealed ack of 32 is 164 bytes, one packet on every link; more would be
 * pieces, and a piece lost would lose them all.
 *
 * **Pure**: the caller passes the clock and sends what takeDue() returns.
 */
class CompactAckQueue
{
public:
  /** @brief The most ids one ack may carry: setLimits() clamps to it. */
  static constexpr int c_maxIdsPerAck = 32;

  /** @brief One ack to send: its contact and the ids it acknowledges, in the order they arrived. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Ack
  {
    QUuid user;
    QList<quint32> messageIds;
  };

  /** @brief A queue whose first id of a contact waits 2 s, c_maxIdsPerAck ids an ack. */
  CompactAckQueue() noexcept = default;

  /**
   * @brief Changes the numbers: what waits already is judged by the new ones.
   * @param delay_msecs How long a contact's first id waits; 0 sends each at the next takeDue(), a negative value is read as 0.
   * @param max_ids The most ids one ack carries, clamped into 1 to c_maxIdsPerAck.
   */
  void setLimits( qint64 delay_msecs, int max_ids ) noexcept;

  /** @brief Queues message_id for user at now_msecs; nothing for a null user or an id already waiting for them. */
  void add( const QUuid& user, quint32 message_id, qint64 now_msecs );

  /**
   * @brief Takes the acks due at now_msecs: a contact whose first id waited the delay, or who holds a full ack.
   * @return One ack per full ack's worth of ids taken, the contacts in uuid order; the rest stays queued.
   */
  [[nodiscard]] QList<Ack> takeDue( qint64 now_msecs );

  /** @brief Drops what waits for user: removed or blocked. */
  void forget( const QUuid& user );

  /** @brief How many contacts have ids waiting. */
  [[nodiscard]] inline qsizetype pendingUsers() const noexcept;

private:
  struct Pending
  {
    qint64 firstAtMsecs{ 0 };
    QList<quint32> ids;
  };

  qint64 m_delayMsecs{ 2000 };
  int m_maxIds{ c_maxIdsPerAck };
  std::map<QUuid, Pending> m_pending; // ordered: the acks of one takeDue() leave in the same order every run
};

// Inline Functions
inline qsizetype CompactAckQueue::pendingUsers() const noexcept { return static_cast<qsizetype>( m_pending.size() ); }

#endif // MM_COMPACTACKQUEUE_H
