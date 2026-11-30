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

#ifndef MM_RELAYREPLAYCOUNTER_H
#define MM_RELAYREPLAYCOUNTER_H

#include <QHash>
#include <QUuid>
#include <QtGlobal>

/**
 * @class RelayReplayCounter
 * @brief The 64-bit counter each sealed relay envelope of this node carries, per recipient, so that a hop's replay is refused for ever.
 *
 * High 32 bits: AnnounceCounter's -- max( epoch seconds at the first
 * sealed envelope of this start, clamped into 32 bits, the last persisted
 * high half + 1 ) -- persisted once per start, so the counter grows
 * across restarts of the sender: the persisted floor covers a clock set
 * backwards, the clock a wiped profile. Low 32 bits: one sequence per
 * recipient from 1, in memory only. A recipient keeps the highest it
 * accepted from this origin and a window below it (RelayReplayWindow).
 *
 * **When a recipient's sequence would pass its largest value** the high
 * half moves on by one -- the caller persists it at once -- and every
 * sequence starts again from 1: every counter of the new high half is
 * above every one of the old. At the largest high half (the year 2106)
 * it stops moving and the counters repeat, refused by their recipients.
 *
 * **What a hop learns from it**, in clear in the envelope's header: the
 * clock second of the start (an Announce says as much on the LAN) and how
 * many envelopes went to that recipient in this run, which a hop that
 * carries them counts anyway.
 *
 * **Pure**: the caller reads the clock (ClockGuard) and the persisted
 * value, and writes high() back when it is made and when it moves.
 */
class RelayReplayCounter
{
public:
  /**
   * @brief Starts a counter.
   * @param now_epoch_secs The clock now, in seconds since 1970; negative is read as zero, beyond 32 bits as the largest value.
   * @param persisted_high The high half the previous start persisted; 0 when none.
   * @param first_sequence Where each recipient's sequence starts, minus one: 0 in production; a test starts it near the top.
   */
  RelayReplayCounter( qint64 now_epoch_secs, quint32 persisted_high, quint32 first_sequence = 0 ) noexcept;

  /** @brief The high half now: the value to persist when the counter is made and whenever next() says it moved. */
  [[nodiscard]] inline quint32 high() const noexcept;

  /**
   * @brief The counter of the next sealed envelope to recipient_uuid: high() in the upper half, its sequence in the lower; never 0.
   * @param recipient_uuid The envelope's final recipient: each recipient has a sequence of its own.
   * @param high_moved Set to true when the sequence wrapped and high() moved on: persist it before the envelope leaves.
   */
  [[nodiscard]] quint64 next( const QUuid& recipient_uuid, bool* high_moved );

private:
  quint32 m_high;
  quint32 m_firstSequence;
  QHash<QUuid, quint32> m_sequences; /**< The last sequence given to each recipient in this high half. */
};

// Inline Functions

inline quint32 RelayReplayCounter::high() const noexcept { return m_high; }

#endif // MM_RELAYREPLAYCOUNTER_H
