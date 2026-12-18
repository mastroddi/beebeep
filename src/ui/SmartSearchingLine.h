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


#ifndef MM_SMARTSEARCHINGLINE_H
#define MM_SMARTSEARCHINGLINE_H

#include <QtGlobal>

/**
 * @class SmartSearchingLine
 * @brief Decides when the user list says BeeBEEP is searching by itself: the banner whose bar only moves.
 *
 * On at a trigger -- the network services starting, a network change, a
 * manual search -- and off once both hold: the reachable peer set has
 * been quiet (Core::isReachablePeerSetQuiet(), `[Scaling]`'s
 * `gossipQuietMsecs`) and the line has been on for minimumOnMsecs. What
 * makes a user think BeeBEEP is not working at startup is an empty list,
 * or one that has stopped, not an incomplete one.
 *
 * **Deliberately a minimum on-time**: at startup nothing has joined the
 * set yet, so it reads "quiet" at once, before the first Announces have
 * been answered; the line would blink off before the first colleague
 * appears. The minimum is the manual search's own window
 * (NetworkDefaults::c_searchIntervalMs, passed in), so every "searching"
 * the user can see lasts the same.
 *
 * **Deliberately pure**: the caller passes the time on its own monotonic
 * clock and the quiet flag, and repaints when evaluate() says the line
 * changed -- AppController, on a UI timer that runs only while the line
 * is on, never on Core's tick.
 */
class SmartSearchingLine
{
public:
  /**
   * @brief Constructs a line that is off until the first start().
   * @param minimum_on_msecs How long the line stays on after a trigger at least.
   */
  explicit SmartSearchingLine( qint64 minimum_on_msecs ) noexcept;

  /**
   * @brief A trigger: the line is on from now_msecs, for minimumOnMsecs at least (a trigger while on extends it).
   * @return True if the line was off.
   */
  bool start( qint64 now_msecs ) noexcept;

  /**
   * @brief Turns the line off once its minimum has passed and the reachable set is quiet.
   * @param now_msecs The caller's monotonic clock, the same start() was given.
   * @param reachable_set_quiet Core::isReachablePeerSetQuiet().
   * @return True if the line has just turned off.
   */
  bool evaluate( qint64 now_msecs, bool reachable_set_quiet ) noexcept;

  /** @brief A search somebody asked for is over, finished or stopped: its own end is said, the line adds nothing. @return True if the line was on. */
  bool stop() noexcept;

  /** @brief Whether the line is on. */
  [[nodiscard]] bool isOn() const noexcept;

private:
  qint64 m_minimumOnMsecs;
  qint64 m_startedAtMsecs{ 0 };
  bool m_on{ false };
};

inline bool SmartSearchingLine::isOn() const noexcept { return m_on; }

#endif // MM_SMARTSEARCHINGLINE_H
