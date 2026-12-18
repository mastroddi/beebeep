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

#ifndef MM_CORETHREADWAIT_H
#define MM_CORETHREADWAIT_H

#include <QObject>

#include <functional>

/**
 * @class CoreThreadWait
 * @brief Runs work on another object's thread and waits for it at most a
 * named budget: the only way the GUI thread waits on Core.
 *
 * Meant for the few moments the operating system gives no other way:
 * the session ending, the system going to sleep, a phone going to the
 * background, the start and the end of the process. Never for a button,
 * a model or a property: those post and read the published state.
 *
 * - runWithin(): the work is done when it returns.
 * - runUntilDoneWithin(): the work is handed a `done` callable and is
 *   done when that is called, from any thread -- for work that finishes
 *   on yet another thread (a datagram written by the network's).
 *
 * - endThreadWithin(): the target's thread has ended, and the work was
 *   the last thing it ran.
 *
 * On the target's own thread the work runs at once, in the call. On
 * another, it is posted to the target and the caller blocks on a
 * semaphore for at most the budget. Either way, a `done` that has not
 * been called yet is waited for, at most the budget: it must therefore
 * never need the waiting thread's event loop to be called.
 *
 * **A late run still happens**: when the budget expires first, the posted
 * work stays queued and runs whenever the target's thread gets to it --
 * after the caller has moved on, perhaps after the moment it was for
 * (a session end's stop running once Windows has been answered). So the
 * work captures by value or by `std::shared_ptr` only, never a reference
 * into the caller's stack, and its effect must be harmless then. A
 * target destroyed before its thread gets to the work drops it unrun.
 *
 * **`done` counts once**: a second call does nothing, nor does one after
 * the budget expired -- the caller has already answered by then.
 *
 * **Deliberately no QFuture and no BlockingQueuedConnection**: the second
 * deadlocks on one thread, and both wait without a deadline. Static
 * functions only: the class holds nothing between two waits.
 */
class CoreThreadWait final
{
public:
  CoreThreadWait() = delete;

  /**
   * @brief Runs @p work on @p target's thread, waiting at most
   * @p budget_msecs for it to return.
   * @param target Whose thread runs work; the work is dropped unrun if it is destroyed first.
   * @param work Captures by value only: it may run after the caller has left.
   * @param budget_msecs How long the caller waits; past it the work still runs, later.
   * @param what What the wait is for, in the log line of an overrun.
   * @return True if the work finished within the budget.
   */
  static bool runWithin( QObject& target, std::function<void()> work, int budget_msecs, const char* what );

  /**
   * @brief Runs @p work on @p target's thread, waiting at most
   * @p budget_msecs for it to call the `done` it is handed.
   * @param target Whose thread runs work; the work is dropped unrun if it is destroyed first.
   * @param work Handed a `done` to call, from any thread, when it has finished; captures by value only.
   * @param budget_msecs How long the caller waits for `done`; past it the work still runs, later.
   * @param what What the wait is for, in the log line of an overrun.
   * @return True if `done` was called within the budget.
   */
  static bool runUntilDoneWithin( QObject& target, std::function<void( std::function<void()> done )> work, int budget_msecs, const char* what );

  /**
   * @brief Ends @p target's thread, with @p last_work run on it once its
   * event loop is over, waiting at most @p budget_msecs for the thread's
   * end: where an object is deleted on the thread it lives on.
   *
   * What was posted to the thread before this call still runs first.
   *
   * **Deliberately never an event for the work itself**: a library may
   * turn the thread's event loop from inside a call (Qt does on Windows,
   * at each Bluetooth adapter it opens), and an event that deletes an
   * object would then delete it under its own method. Past its loop the
   * thread has no such call left on its stack, and still has the event
   * dispatcher that timers and children need to go. The thread ends even
   * when the library takes the request to end inside such a turn.
   * @param target An object on the thread to end, never the caller's own; the last work may delete it. The thread runs its loop already.
   * @param last_work Captures by value only: past the budget it still runs, later.
   * @param budget_msecs How long the caller waits for the thread's end.
   * @param what What the wait is for, in the log line of an overrun.
   * @return True if the thread ended within the budget; false, and the thread may still be running: it must not be destroyed.
   */
  static bool endThreadWithin( QObject& target, std::function<void()> last_work, int budget_msecs, const char* what );
};

#endif // MM_CORETHREADWAIT_H
