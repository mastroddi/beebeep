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

#ifndef MM_AUDIOCLOCK_H
#define MM_AUDIOCLOCK_H

#include <QtGlobal>

#include <chrono>
#include <functional>

/**
 * @brief A clock in milliseconds, injected wherever time decides something, so a test can drive it.
 *
 * **The default is the monotonic clock** (`std::chrono::steady_clock`,
 * `CLOCK_MONOTONIC` on Linux, as `QElapsedTimer`): two processes on one machine read the same
 * value at the same instant, which is what lets a mark's emission in one
 * process be paired with its hearing in the other without carrying any
 * time on the wire.
 */
using AudioClock = std::function<qint64()>;

/** @brief The same clock in fractional milliseconds, where a millisecond is too coarse (a mark's emission and hearing). */
using AudioPreciseClock = std::function<double()>;

/** @brief The monotonic clock's current value in milliseconds. */
[[nodiscard]] inline qint64 monotonicMsecs() noexcept
{
  return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
}

/** @brief The monotonic clock's current value in fractional milliseconds. */
[[nodiscard]] inline double monotonicMsecsPrecise() noexcept
{
  return std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now().time_since_epoch() ).count();
}

#endif // MM_AUDIOCLOCK_H
