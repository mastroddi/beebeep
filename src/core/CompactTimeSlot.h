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


#ifndef MM_COMPACTTIMESLOT_H
#define MM_COMPACTTIMESLOT_H

#include <QDateTime>

/**
 * @namespace CompactTimeSlot
 * @brief The common time slot a clear compact presence carries as its counter: whole minutes since 2026-01-01 UTC.
 *
 * A presence in a Tagged envelope travels in clear. A counter of the
 * sender's own -- the second its network thread started, say -- would be
 * the same in every presence until the next restart, and would let a
 * stranger link every rotation of the beacon id to one person. The minute
 * since a fixed date is the same number for everybody at one moment: it
 * still only grows, so a replayed older presence stays stale, and it says
 * nothing about who sent it.
 *
 * **Deliberately the caller's clock** (ClockGuard's now()): a wrong clock
 * makes the slot wrong, and the slot only orders one sender's presences,
 * a hint -- never what decides a message.
 */
namespace CompactTimeSlot
{

/** @brief 2026-01-01T00:00:00Z in seconds since 1970: slot 0. */
constexpr qint64 c_epochSecs = 1767225600;

/** @brief The slot of now: minutes since c_epochSecs, 0 before it or for an invalid time. */
[[nodiscard]] quint64 at( const QDateTime& now );

} // namespace CompactTimeSlot

#endif // MM_COMPACTTIMESLOT_H
