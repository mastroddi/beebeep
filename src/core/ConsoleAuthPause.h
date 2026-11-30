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

#ifndef MM_CONSOLEAUTHPAUSE_H
#define MM_CONSOLEAUTHPAUSE_H

#include <QtGlobal>

/**
 * @class ConsoleAuthPause
 * @brief How long the console waits before it answers the next password, after a wrong one.
 *
 * Three wrong passwords end a connection, but a new connection costs
 * nothing: without a pause, a process could try passwords as fast as it
 * connects. **One pause for the whole console**, every connection: the
 * first wrong password after a right one (or since the start) holds the
 * next `auth` for firstPauseMs(), each further one doubles it, up to
 * maxPauseMs(); a right password ends it. The caller holds a password
 * that comes during the pause and answers it once the pause is over --
 * never refused for coming early.
 *
 * Plain time in milliseconds, given by the caller: the tests pass their own.
 */
class ConsoleAuthPause
{
public:
  static constexpr qint64 c_firstPauseMs = 1000;
  static constexpr qint64 c_maxPauseMs = 30000;

  explicit ConsoleAuthPause( qint64 first_pause_ms = c_firstPauseMs, qint64 max_pause_ms = c_maxPauseMs ) noexcept;

  /** @brief A wrong password, answered at now_ms: the pause starts, or doubles. True when it starts (a new burst of misses). */
  bool missed( qint64 now_ms ) noexcept;
  /** @brief A right password: no pause any more. */
  void succeeded() noexcept;
  /** @brief How long a password arriving at now_ms waits before it is judged; 0 when it is judged at once. */
  [[nodiscard]] qint64 remainingMs( qint64 now_ms ) const noexcept;
  [[nodiscard]] qint64 firstPauseMs() const noexcept;
  [[nodiscard]] qint64 maxPauseMs() const noexcept;

private:
  qint64 m_firstPauseMs;
  qint64 m_maxPauseMs;
  qint64 m_currentPauseMs{ 0 }; // 0: no miss since the last right password
  qint64 m_pausedUntilMs{ 0 };
};

#endif // MM_CONSOLEAUTHPAUSE_H
