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


#ifndef MM_ANNOUNCECOUNTER_H
#define MM_ANNOUNCECOUNTER_H

#include <QtGlobal>

/**
 * @class AnnounceCounter
 * @brief The 64-bit counter every Announce and Bye of this node carries.
 *
 * High 32 bits: max( epoch seconds at the sender's start clamped at zero,
 * the last persisted high half + 1 ); low 32 bits: the sequence of this
 * start, from 1. A receiver ignores a counter not above the last one it
 * accepted from that uuid, so the counter must grow across restarts of the
 * sender too: the epoch covers a wiped profile, the persisted value a
 * clock set backwards.
 *
 * **Clamped at zero before use**: a machine with a dead RTC battery can
 * start before 1970, and a negative value cast into the high half would be
 * a huge counter, persisted from then on. A clock in the future only leaves
 * the persisted value high: still monotonic, harmless.
 *
 * **Pure**: the caller reads the clock (ClockGuard) and the persisted value,
 * builds one counter per start of the sender, and writes high() back once --
 * never while the sender runs.
 */
class AnnounceCounter
{
public:
  /**
   * @brief Starts a counter.
   * @param now_epoch_secs The clock at the sender's start, in seconds since 1970; negative is read as zero, beyond 32 bits as the largest value.
   * @param persisted_high The high half the previous start persisted; 0 when none.
   */
  AnnounceCounter( qint64 now_epoch_secs, quint32 persisted_high ) noexcept;

  /** @brief The high half of this start -- the value to persist, once. */
  [[nodiscard]] inline quint32 high() const noexcept;

  /**
   * @brief The next counter to send: high() in the upper half, the sequence (from 1) in the lower.
   *
   * The sequence stops at its largest value instead of wrapping (four
   * billion datagrams, 13 years at the domain's budget): a repeat is ignored
   * by the receivers, a wrap would go backwards.
   */
  [[nodiscard]] quint64 next() noexcept;

  /** @brief The counter next() returned last; 0 before the first. */
  [[nodiscard]] quint64 last() const noexcept;

private:
  quint32 m_high;
  quint32 m_sequence{ 0 };
};

// Inline Functions
inline quint32 AnnounceCounter::high() const noexcept { return m_high; }

#endif // MM_ANNOUNCECOUNTER_H
