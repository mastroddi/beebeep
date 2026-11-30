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

#ifndef MM_RELAYREPLAYWINDOW_H
#define MM_RELAYREPLAYWINDOW_H

#include <QtGlobal>

/**
 * @class RelayReplayWindow
 * @brief Which sealed relay envelopes of one origin this side has accepted, by their RelayReplayCounter: a replay is refused for ever.
 *
 * The highest counter accepted and a bitmap of the window below it, as
 * DTLS's and IPsec's anti-replay: a counter above the highest is accepted
 * and slides the window; one inside the window is accepted once, so two
 * copies overtaking each other on two routes both arrive; one below the
 * window, or seen, is refused. **The window is not stored**: a restart
 * starts from the persisted highest with every counter at or below it
 * taken as seen -- a copy still in flight across the restart is refused,
 * and its sender's retry seals it again under a new counter.
 *
 * **Counter 0 is refused**: no sender writes it on a sealed envelope.
 */
class RelayReplayWindow
{
public:
  /** @brief The largest window: one bit a counter, in one quint64. */
  static constexpr int c_maxWindow = 64;

  /** @brief Why accept() answered as it did. */
  enum class Verdict : quint8
  {
    Accepted,    /**< New: taken, the window updated. */
    Zero,        /**< Counter 0: no sender writes it. */
    Seen,        /**< Inside the window and taken already, or at or below the persisted highest after a restart. */
    BelowWindow  /**< Older than the window reaches: refused as a replay. */
  };

  /** @brief Starts from highest_persisted, everything at or below it taken as seen; 0 when this origin never sealed to us. */
  explicit RelayReplayWindow( quint64 highest_persisted = 0 ) noexcept;

  /**
   * @brief Takes counter if it is new.
   * @param counter The envelope's replay counter, as its origin sealed it; 0 is refused.
   * @param window How many counters below the highest are still accepted once, clamped to 1..c_maxWindow.
   */
  [[nodiscard]] Verdict accept( quint64 counter, int window ) noexcept;

  /** @brief The highest counter accepted: what is persisted with the origin's row. */
  [[nodiscard]] inline quint64 highest() const noexcept;

private:
  quint64 m_highest;
  quint64 m_seen{ ~quint64( 0 ) }; /**< Bit i: highest - i was taken. All set at the start: nothing at or below the persisted highest is new. */
};

// Inline Functions

inline quint64 RelayReplayWindow::highest() const noexcept { return m_highest; }

#endif // MM_RELAYREPLAYWINDOW_H
