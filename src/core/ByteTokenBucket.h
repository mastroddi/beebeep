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



#ifndef MM_BYTETOKENBUCKET_H
#define MM_BYTETOKENBUCKET_H

#include <QtGlobal>

/**
 * @class ByteTokenBucket
 * @brief A token bucket counting bytes on a monotonic clock: a burst, refilled at a steady rate, never past the burst.
 *
 * Starts full. tryTake() refills for the time since the last call, then
 * takes the bytes if the bucket holds them all, or takes nothing. The
 * tokens are kept in thousandths of a byte, so a slow rate read every
 * millisecond loses nothing to rounding. A clock that goes back refills
 * nothing.
 *
 * Pure: the caller passes the clock.
 */
class ByteTokenBucket
{
public:
  /**
   * @brief A full bucket.
   * @param burst_bytes The most it holds; at least 0.
   * @param bytes_per_sec What it gains a second; at least 0.
   * @param now_msecs The clock, monotonic milliseconds.
   */
  ByteTokenBucket( qint64 burst_bytes, qint64 bytes_per_sec, qint64 now_msecs ) noexcept;

  /** @brief Refills to now_msecs, then takes bytes if they are all there; false takes nothing. */
  [[nodiscard]] bool tryTake( qint64 bytes, qint64 now_msecs ) noexcept;

  /** @brief New numbers from now on; what it holds is cut to the new burst. */
  void setLimits( qint64 burst_bytes, qint64 bytes_per_sec ) noexcept;

  /** @brief The whole bytes it holds at now_msecs, refilled. */
  [[nodiscard]] qint64 available( qint64 now_msecs ) noexcept;

private:
  void refill( qint64 now_msecs ) noexcept;

  qint64 m_burstBytes;
  qint64 m_bytesPerSec;
  qint64 m_milliBytes;  // what it holds, in thousandths of a byte
  qint64 m_lastMsecs;
};

#endif // MM_BYTETOKENBUCKET_H
