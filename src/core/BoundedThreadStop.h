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

#ifndef MM_BOUNDEDTHREADSTOP_H
#define MM_BOUNDEDTHREADSTOP_H

#include <QDeadlineTimer>
#include <QLoggingCategory>
#include <QMetaObject>
#include <QObject>
#include <QThread>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>

/**
 * @class BoundedThreadStop
 * @brief The one way a thread that runs a device or a capture is waited for: within a deadline, and left running past it.
 *
 * A thread stuck in a device (a microphone, a screen capture) never ends, and a plain QThread::wait() on its owner's
 * thread -- Core's at the end of a call or a share, the main thread at the quit -- stopped that thread for good with it.
 * Here the wait ends at its deadline whatever the thread does: the owner goes on, the thread is **left running**, one
 * warning says which and for how long it was waited for, and the caller reports it (ThreadsLeftRunning, directly or
 * through PluginHostInterface::noteThreadLeftRunning()).
 *
 * **Deliberately leaked, never destroyed while running**: destroying a running QThread aborts the process ("Destroyed
 * while thread is still running"). stopWithin() releases the owner's pointer and lets the thread delete itself if it ever
 * ends (finished -> deleteLater); its worker objects already go the same way. Whatever the left thread can still reach
 * of its owner must be cut before the call -- signals are disconnected with their receiver, nothing else is.
 *
 * **Header-only**: the call and screen-share plugins include this folder but do not link the core library.
 */
class BoundedThreadStop
{
public:
  enum class Outcome
  {
    Ended,      ///< the thread ended within the deadline and was destroyed
    LeftRunning ///< the deadline passed: the thread runs on, released by its owner
  };

  BoundedThreadStop() = delete;

  /**
   * @brief Asks thread's event loop to end and waits for it at most msecs; a thread still running is released and left so.
   * @param thread The owner's thread; null afterwards either way. A null one is Ended.
   * @param msecs The longest wait.
   * @param category Where the warning goes: the caller's own category.
   * @param who The owner, for the warning ("CallSession").
   * @return Ended, or LeftRunning: the caller then reports it.
   */
  static Outcome stopWithin( std::unique_ptr<QThread>& thread, int msecs, const QLoggingCategory& category, const char* who )
  {
    if( !thread )
      return Outcome::Ended;
    thread->quit();
    if( thread->wait( QDeadlineTimer( msecs ) ) )
    {
      thread.reset();
      return Outcome::Ended;
    }
    qCWarning( category ).nospace() << who << ": the thread " << thread->objectName() << " did not end within " << msecs << " ms -- left running";
    QThread* left = thread.release();
    QObject::connect( left, &QThread::finished, left, &QObject::deleteLater );
    // Ended between the wait and the connection: its finished() is gone already. A second deleteLater() is harmless.
    if( left->isFinished() )
      left->deleteLater();
    return Outcome::LeftRunning;
  }

  /**
   * @brief Runs act on context's thread and waits for it at most msecs; at once when already there.
   *
   * **act may still run after a timeout**, once the thread is free again: it captures only what lives with that thread
   * (its worker), never the caller.
   * @return True when act ran within the deadline.
   */
  [[nodiscard]] static bool runOnThreadWithin( QObject* context, std::function<void()> act, int msecs )
  {
    if( QThread::currentThread() == context->thread() )
    {
      act();
      return true;
    }
    struct Latch
    {
      std::mutex mutex;
      std::condition_variable done;
      bool ran = false;
    };
    auto latch = std::make_shared<Latch>();
    QMetaObject::invokeMethod( context, [ latch, act = std::move( act ) ]()
    {
      act();
      {
        std::lock_guard<std::mutex> lock( latch->mutex );
        latch->ran = true;
      }
      latch->done.notify_all();
    }, Qt::QueuedConnection );
    std::unique_lock<std::mutex> lock( latch->mutex );
    return latch->done.wait_for( lock, std::chrono::milliseconds( msecs ), [ &latch ]() { return latch->ran; } );
  }
};

#endif // MM_BOUNDEDTHREADSTOP_H
