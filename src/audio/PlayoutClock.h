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

#ifndef MM_PLAYOUTCLOCK_H
#define MM_PLAYOUTCLOCK_H

#include "AudioClock.h"

#include <QObject>

#include <functional>

class QTimer;

/**
 * @class PlayoutClock
 * @brief A steady tick for a playout: every period, on the clock's own schedule, whatever the sound device's pulls look like.
 *
 * Tick n is due at the start plus n periods. **The phase never
 * accumulates**: each timer is armed for the next tick's due time read
 * against the clock, so a tick 3 ms late makes the next one come 3 ms
 * sooner, and a thread that was held up runs every tick it missed at once
 * (at most c_maxCatchUpTicks: beyond that -- a system suspended, a debugger
 * -- the schedule starts again from now, and resyncs() counts it).
 *
 * **Paced or pumped**, as the synthetic devices: a single-shot
 * Qt::PreciseTimer in a call, pump() from a test's own clock.
 *
 * Lives on the thread that creates it, which must run an event loop when paced.
 */
class PlayoutClock : public QObject
{
  Q_OBJECT
public:
  /** @brief Ticks run in a row at most when the thread was held up; beyond, the schedule restarts from now. */
  static constexpr int c_maxCatchUpTicks = 25;

  using TickHandler = std::function<void()>;

  PlayoutClock( int period_msecs, bool paced = true, AudioPreciseClock clock = monotonicMsecsPrecise, QObject* parent = nullptr );

  /** @brief Starts ticking, the first tick at once; the handler runs once per tick until stop(). */
  void start( TickHandler handler );
  void stop();
  [[nodiscard]] bool isActive() const noexcept { return m_active; }

  /** @brief Runs every tick due by the clock now, then (paced) arms the timer for the next. */
  void pump();

  [[nodiscard]] int periodMsecs() const noexcept { return m_periodMsecs; }
  /** @brief Ticks run since start(). */
  [[nodiscard]] qint64 ticks() const noexcept { return m_ticks; }
  /** @brief Times the schedule started again from now, too far behind to catch up. */
  [[nodiscard]] int resyncs() const noexcept { return m_resyncs; }

private:
  int m_periodMsecs;
  AudioPreciseClock m_clock;
  QTimer* mp_timer = nullptr;
  TickHandler m_handler;
  bool m_active = false;
  double m_startMsecs = 0.0;
  qint64 m_scheduled = 0; ///< Ticks of the current schedule run so far
  qint64 m_ticks = 0;
  int m_resyncs = 0;
};

#endif // MM_PLAYOUTCLOCK_H
