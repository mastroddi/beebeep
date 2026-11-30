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

#ifndef MM_BOOTCLOCK_H
#define MM_BOOTCLOCK_H

#include <QtGlobal>

/**
 * @namespace BootClock
 * @brief Time since the machine started, **counting the time it slept**: what "really went by" means to a person.
 *
 * QElapsedTimer is `std::chrono::steady_clock` since Qt 6.6, and that
 * clock stops while the machine sleeps (Qt's own words: "it usually does
 * not include the time the system has spent in sleep states"): a phone
 * asleep 26 minutes, or a laptop's lid closed overnight, comes back with
 * the wall clock ahead of it by exactly that long. For a timeout that is
 * what one wants; for comparing against the wall clock it is wrong.
 *
 * One clock per platform, each monotonic, untouched by a date change, and
 * running through sleep: `CLOCK_BOOTTIME` on Linux and Android,
 * `mach_continuous_time()` on Apple, `GetTickCount64()` on Windows (the
 * interrupt time, which counts sleep and hibernation, at the tick's
 * 10-16 ms resolution). Elsewhere `steady_clock`, which may not.
 */
namespace BootClock
{

/** @brief Milliseconds since an arbitrary start (usually the boot), sleep included; only a difference of two readings means anything. */
[[nodiscard]] qint64 msecs() noexcept;

} // namespace BootClock

#endif // MM_BOOTCLOCK_H
