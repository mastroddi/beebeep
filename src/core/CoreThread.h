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

#ifndef MM_CORETHREAD_H
#define MM_CORETHREAD_H

#include <QList>
#include <QObject>

#include <atomic>
#include <functional>
#include <memory>

class QThread;

/**
 * @class CoreThread
 * @brief Owns the thread named "Core": builds what runs there, waits for it within a budget, ends it within another.
 *
 * What is built is the caller's: a build function run on the thread at
 * start(), a teardown run there at stop(). The application's builds its
 * services (Core, the publisher, the network and the database behind
 * them); a test's may build a bare Core and its publisher, with no
 * network at all. Every bounded wait goes through CoreThreadWait, so it
 * has a budget and never blocks the waiting thread for longer; the start's
 * patient wait alone has none (waitPatiently()).
 *
 * **A late run still happens**: a build or a teardown past its budget is
 * not abandoned -- it keeps running on the thread, and its effect comes
 * after the caller has moved on. So both capture by value or by
 * `std::shared_ptr` only, never a reference into the caller's stack.
 *
 * **Deliberately one posted work for the end**: the teardown, the
 * deletion of the object the waits target (context()) and the thread's
 * quit run in that order in a single call on the thread, so a teardown
 * that runs late still runs before the thread ends, never dropped by a
 * quit that overtook it.
 *
 * **Deliberately a count of the works under way, not only a post behind
 * them**: a work may run an event loop of its own (the keyring's wait), and
 * that loop runs whatever is posted meanwhile, so a post behind it says
 * nothing about it having returned. waitPatiently() and stop() read the count.
 *
 * **Never destroyed while running**: a thread still running when its
 * owner goes (a teardown that never returned, or no stop() at all) is
 * left behind with a warning rather than destroyed, which would abort
 * the process.
 */
class CoreThread : public QObject
{
  Q_OBJECT
public:
  /** @brief Ready to start(); no thread yet. */
  explicit CoreThread( QObject* parent = nullptr );

  /** @brief Ends nothing: a thread still running is left behind (see the class's comment), one that ended is deleted. */
  ~CoreThread() override;

  CoreThread( const CoreThread& ) = delete;
  CoreThread& operator=( const CoreThread& ) = delete;

  /**
   * @brief Starts the thread named "Core" and runs build there, waiting at most budget_msecs for it to return.
   *
   * Called once. An object build creates has the thread as its own: it is
   * created there, so nothing needs moving. One the caller built before,
   * that Core alone uses from now on, is given in adopted: moved onto the
   * thread before build runs, as only its own thread may push it.
   *
   * **Deliberately nothing posted before the thread runs**: the build is
   * posted once the thread has emitted QThread::started(), its event
   * dispatcher made; posting earlier wakes a dispatcher still being built
   * (ThreadSanitizer saw it). That wait is patient like the build's (past
   * the budget a warning, and it goes on), and the build then has its
   * whole budget: an overrun's warning names the budget given.
   * @param build Run on Core's thread, first of anything there.
   * @param budget_msecs How long the caller waits for build to return once the thread runs (and, apart, for the thread to run); past it build still runs, later.
   * @param adopted Objects of the caller's thread, with no parent, moved onto Core's thread first; the caller keeps owning them.
   * @return True if build returned within the budget.
   */
  [[nodiscard]] bool start( std::function<void()> build, int budget_msecs, const QList<QObject*>& adopted = {} );

  /**
   * @brief Waits, however long it takes, for everything posted to Core's thread so far (a build past its budget): a warning at every warn_msecs.
   *
   * **Deliberately no deadline**: for the start alone, where Core's build
   * may wait on the person -- a keyring's unlock prompt, a keychain's "Always
   * Allow" -- or take long on its own (a large import, a migration on a
   * slow disk), and where giving up would only mean not starting.
   *
   * **Given up only when asked**: give_up is read every tenth of a second,
   * on the waiting thread -- the operating system's request to end, which
   * a blocked thread's event loop cannot deliver. What was posted is left
   * to run, or to end with the process: a build inside a prompt may never
   * return.
   * @param warn_msecs How often, while the wait lasts, a warning is logged.
   * @param what What the wait is for, in the warning.
   * @param give_up True ends the wait; empty: never given up.
   * @return False before start(), from stop(), or given up; true once all of it ran.
   */
  bool waitPatiently( int warn_msecs, const char* what, const std::function<bool()>& give_up = {} );

  /**
   * @brief Runs work on Core's thread, after everything posted there before, waiting at most budget_msecs.
   * @param work Runs once on Core's thread; it may still run after a budget expired.
   * @param budget_msecs How long the caller waits for work to return.
   * @param what What the wait is for, in the log line of an overrun.
   * @return True if work returned within the budget; false too before start() or after stop().
   */
  bool runOn( std::function<void()> work, int budget_msecs, const char* what );

  /**
   * @brief Runs teardown on Core's thread, then ends the thread, both within budget_msecs.
   *
   * From it, runOn() refuses and context() is null. Past the budget the
   * thread is left running, its teardown still to come; isRunning() says
   * so, and it ends by itself once the teardown has returned. A start()
   * or runOn() work still under way past the budget: false with no teardown at all.
   * @param teardown Run on Core's thread, after everything posted there before; it destroys what build created.
   * @param budget_msecs How long the caller waits for the teardown and the end together.
   * @return True if the thread ended within the budget.
   */
  bool stop( std::function<void()> teardown, int budget_msecs );

  /** @brief The thread, from start() until this object goes; null before start(). Not thread(), which is this object's own. */
  [[nodiscard]] QThread* coreThread() const noexcept;

  /** @brief An object living on Core's thread, for a post or a wait aimed at it; null before start() and from stop(). Read on this object's thread. */
  [[nodiscard]] QObject* context() const noexcept;

  /** @brief True from start() until the thread has ended. */
  [[nodiscard]] bool isRunning() const;

private:
  /** @brief work, counted in m_worksUnderWay from this call until it returns on Core's thread. */
  [[nodiscard]] std::function<void()> counted( std::function<void()> work );

  std::shared_ptr<std::atomic<int>> mp_worksUnderWay{ std::make_shared<std::atomic<int>>( 0 ) };  ///< Shared with the works: a late one finds it alive whoever went first.
  QThread* mp_thread{ nullptr };   ///< Deleted with this object once ended; left behind, never deleted, while running.
  QObject* mp_context{ nullptr };  ///< Lives on mp_thread, deleted there by stop()'s work; set to null here first, so it is only ever read on this object's thread.
};

inline QThread* CoreThread::coreThread() const noexcept { return mp_thread; }
inline QObject* CoreThread::context() const noexcept { return mp_context; }

#endif // MM_CORETHREAD_H
