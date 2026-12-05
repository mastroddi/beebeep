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

#ifndef MM_GUISTALLWATCHDOG_H
#define MM_GUISTALLWATCHDOG_H

#include "DiagnosticsConfig.h"

#include <QObject>
#include <QTimer>

#include <atomic>
#include <memory>

class NetworkStats;

/**
 * @class GuiStallWatchdog
 * @brief Times how long the main thread takes to answer a probe, and reports every answer later than DiagnosticsConfig::guiStallWarnMsecs as a stall.
 *
 * Every guiStallProbeMsecs, once the last probe has been answered, it
 * posts a new one to an object living on the watched thread; the probe
 * only writes the time it ran. A probe still unanswered past
 * guiStallWarnMsecs opens a stall (one warning, and the ongoing gauge in
 * NetworkStats); its answer closes it (one warning with the duration,
 * NetworkStats::noteGuiStallEnded(), stallEnded()). A stall shorter than
 * the next check is seen only at its end, with that single line.
 *
 * **Deliberately lives on another thread than the one it watches**:
 * a probe answered late is seen only by a thread that kept running.
 * Nothing here waits on the watched thread -- the probe is posted, and
 * its answer is a store the watchdog reads at its own next check -- save
 * the backtrace below, which waits at most a second for the signal's
 * handler, never for the watched thread's event loop.
 *
 * **One probe at a time, never abandoned**: stop() keeps the outstanding
 * probe, and start() times it again from then. A new probe is posted only
 * once the last one ran, so an answer always belongs to the probe it is
 * compared with.
 *
 * **The probe's answer time is the measure, not the check's**: the
 * duration is "answered at" minus "posted at", both on a monotonic clock,
 * so a watchdog thread that was itself late to check does not lengthen it.
 * It is at most one probe interval longer than the stall: the probe may
 * have been posted that much before the watched thread stopped.
 *
 * **A stall of the main thread past 5 s has it write its backtrace**
 * (MainThreadBacktrace), once per stall, followed by a line naming the
 * stage: the function it is blocked in, not only the stage.
 *
 * Paused with the heartbeat (stop()/start()), so it never keeps a phone
 * awake in the background; a stall under way at stop() is dropped, not
 * counted -- a system suspended is no stall.
 */
class GuiStallWatchdog : public QObject
{
  Q_OBJECT
public:
  /**
   * @brief Builds the watchdog, stopped until start().
   * @param watched An object living on the thread to watch (the application object for the main thread); must outlive this one.
   * @param stats Where every stall is counted; must outlive this one.
   * @param parent Optional QObject parent.
   */
  GuiStallWatchdog( QObject& watched, NetworkStats& stats, QObject* parent = nullptr );

  /** @brief The numbers in force. */
  [[nodiscard]] inline const DiagnosticsConfig& config() const noexcept;

  /** @brief Whether it is probing (start() called, stop() not since). */
  [[nodiscard]] inline bool isActive() const noexcept;

public slots:
  /** @brief Takes new numbers: the next check already runs at the new interval. Clamped by DiagnosticsConfigStore before it gets here. */
  void setConfig( const DiagnosticsConfig& diagnostics_config );

  /** @brief Starts probing, or resumes; a no-op while active. */
  void start();

  /** @brief Stops probing (the heartbeat paused); a stall under way is dropped. A no-op while stopped. */
  void stop();

signals:
  /**
   * @brief A stall of the watched thread ended.
   * @param duration_msecs From the probe's post to its answer.
   */
  void stallEnded( qint64 duration_msecs );

private:
  /** @brief One check: opens a stall on an overdue probe, or closes it and posts the next probe once the last one ran. */
  void onCheck();

  /** @brief Whether the watched thread is the main thread: only its backtrace can be asked. */
  [[nodiscard]] bool watchesTheMainThread() const;

  /** @brief Posts a new probe to the watched thread, stamped now_msecs. */
  void postProbe( qint64 now_msecs );

  QObject& m_watched;
  NetworkStats& m_stats;
  DiagnosticsConfig m_config;
  QTimer m_checkTimer;

  /**
   * @brief When the watched thread ran the last probe, on the monotonic clock; c_pending while the probe has not run.
   *
   * **Shared, not a member the probe reaches through this**: the probe
   * may run after this object is gone, and then writes only into its own
   * copy of the pointer.
   */
  std::shared_ptr<std::atomic<qint64>> mp_answeredAtMsecs;
  qint64 m_postedAtMsecs{ 0 }; /**< When the outstanding probe was posted -- or timed again from, by start(). */
  bool m_inStall{ false };     /**< The outstanding probe is past guiStallWarnMsecs and its start was logged. */
  const char* mp_stallStage{ nullptr }; /**< MainThreadStage at the stall's start, named again at its end (the stage may be over by then). */
  bool m_backtraceAsked{ false };      /**< This stall already had the main thread write its backtrace. */
};

inline const DiagnosticsConfig& GuiStallWatchdog::config() const noexcept { return m_config; }
inline bool GuiStallWatchdog::isActive() const noexcept { return m_checkTimer.isActive(); }

#endif // MM_GUISTALLWATCHDOG_H
