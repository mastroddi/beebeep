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

#ifndef MM_TICKMANAGER_H
#define MM_TICKMANAGER_H

#include <QObject>
#include <QTimer>

/**
 * @class TickManager
 * @brief Single periodic heartbeat shared by every part of the application that needs one.
 *
 * Emits tickEvent() at a fixed interval so that unrelated subsystems -- a
 * ConnectionSocket's keepalive/timeout bookkeeping on the network thread, a
 * tray icon blinking on the UI thread, and so on -- can all be driven by one
 * shared QTimer instead of each running its own. tickEvent() carries no
 * payload: each listener tracks whatever state it needs on its own (see
 * ConnectionSocket::onTickEvent()), so this class stays a pure heartbeat.
 *
 * Thread affinity: startTicks(), stopTicks() and isActive() must only be
 * called from the thread that owns this instance, same as any QTimer. This
 * is not enforced with a lock, because a lock would not make it safe anyway
 * -- QTimer itself cannot be started or stopped from another thread even
 * with external synchronization. Listening to tickEvent() from a different
 * thread is safe and requires nothing extra: Qt automatically delivers a
 * signal to a slot living on another thread through that thread's own event
 * loop, so a ConnectionSocket on a network thread or a widget on the UI
 * thread can both connect to it directly.
 */
class TickManager : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the heartbeat timer, stopped until startTicks() is called.
   * @param interval_msecs Milliseconds between tickEvent() emissions once started.
   * @param parent Optional QObject parent.
   */
  explicit TickManager( int interval_msecs = 1000, QObject* parent = Q_NULLPTR );

  /**
   * @brief Reports whether the heartbeat is currently running.
   * @return True if startTicks() has been called and stopTicks() has not since.
   */
  [[nodiscard]] inline bool isActive() const;

  /**
   * @brief The interval this heartbeat was constructed with, in milliseconds.
   *
   * Handed to NetworkStats so a measured gap between two ticks can be told
   * apart from a late one without any receiver of tickEvent() having to
   * assume what the interval is.
   */
  [[nodiscard]] inline int intervalMsecs() const noexcept;

public slots:
  /**
   * @brief Starts emitting tickEvent() at the configured interval; a no-op if already running.
   */
  void startTicks();

  /**
   * @brief Stops emitting tickEvent(); a no-op if not running.
   */
  void stopTicks();

signals:
  /**
   * @brief Emitted once per configured interval while the heartbeat is running.
   */
  void tickEvent();

private:
  QTimer m_timer;
};

// Inline Functions
inline bool TickManager::isActive() const { return m_timer.isActive(); }
inline int TickManager::intervalMsecs() const noexcept { return m_timer.interval(); }

#endif // MM_TICKMANAGER_H
