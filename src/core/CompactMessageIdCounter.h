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


#ifndef MM_COMPACTMESSAGEIDCOUNTER_H
#define MM_COMPACTMESSAGEIDCOUNTER_H

#include <QtGlobal>

#include <optional>

/**
 * @class CompactMessageIdCounter
 * @brief The 4-byte ids of the messages this installation sends to one recipient on a narrow link, reserved before they are used.
 *
 * A sequence that never goes back: every reservation starts at the later
 * of the guarded clock's seconds since 1970 and the persisted ceiling,
 * then grows by one per message. Core keeps one per recipient of private
 * messages; both ends store a private message under
 * CompactMessageUuid::fromLocal()/fromPeer() of the pair and its id, so
 * the same id to two recipients is two different messages.
 *
 * **Reserved, then taken**: what is persisted is a ceiling, every id below
 * it possibly handed out, written and synced before any id under it is
 * used -- so a restart goes on from it and never repeats one. A person's
 * single send reserves one (one sync, ~13 ms on Core's thread, measured);
 * **a known batch reserves exactly what it needs with one sync**: a
 * forward of the selected messages, a text sent to many people. A clean
 * quit writes back nextId() where ids are left unused (hasUnused()), so a
 * batch cut short wastes none; only a crash skips ahead.
 *
 * **Deliberately seeded by the clock**:
 * max( clock seconds, persisted ceiling ), the rule AnnounceCounter's high
 * half follows. An old copy of this installation coming back -- a backup
 * restored, a folder put back by hand, a machine's snapshot -- carries an
 * old ceiling; the clock puts its next ids above everything the original
 * sent since at one a second, where a counter alone would reuse them and
 * the recipient would take the new texts for copies of the old ones. It
 * covers what the former random start was for, too: a wiped profile
 * starts at "now", above every id its peers remember. The clock is
 * ClockGuard's, never the system's raw one: below a floor (a dead battery,
 * the machine offline) it is the last time this machine knew to be true,
 * plus the time elapsed. **Never lowered**: a ceiling above the clock
 * stays (a clock behind changes nothing). **Written limits**: a clock far
 * ahead raises the ids for good -- harmless, still unique, as the guard
 * has no ceiling by its own choice; one at or past the field's end (2106)
 * is ignored and the ceiling counts on; more than one message a second to
 * one recipient runs ahead of the clock by that many seconds, so a restore
 * within that lead may still meet its own ids. The id is only a
 * deduplication key and travels only sealed for its recipient: nobody
 * else reads the time in it. It wraps only at the field's very end.
 *
 * **Pure**: the caller reads the persisted ceiling, writes and syncs what
 * reserve() returns, and writes nextId() back at a clean quit.
 */
class CompactMessageIdCounter
{
public:
  /** @brief Starts from next_id, the persisted ceiling of the previous run, or 0 for a new recipient (the first reservation lifts it to the clock); nothing reserved yet. */
  explicit CompactMessageIdCounter( quint32 next_id ) noexcept;

  /**
   * @brief Makes at least count ids reserved past nextId().
   * @return The new ceiling, to write and sync before take() hands out any of them; none when the ids reserved already cover count.
   */
  [[nodiscard]] std::optional<quint32> reserve( quint32 count, qint64 clock_secs ) noexcept;

  /** @brief The id of the message being sent; advances the counter, wrapping after the largest value. Only while hasUnused(). */
  [[nodiscard]] quint32 take() noexcept;

  /** @brief Whether ids are reserved and not taken: what a clean quit writes back as nextId(). */
  [[nodiscard]] inline bool hasUnused() const noexcept;

  /** @brief The id the next take() returns. */
  [[nodiscard]] inline quint32 nextId() const noexcept;

private:
  quint32 m_nextId;
  quint32 m_ceiling; // the persisted bound: ids from m_nextId up to it, excluded, are reserved
};

// Inline Functions
inline bool CompactMessageIdCounter::hasUnused() const noexcept { return m_nextId != m_ceiling; }
inline quint32 CompactMessageIdCounter::nextId() const noexcept { return m_nextId; }

#endif // MM_COMPACTMESSAGEIDCOUNTER_H
