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

#ifndef MM_THREADHANDOFF_H
#define MM_THREADHANDOFF_H

#include <memory>
#include <utility>

#if defined( __SANITIZE_THREAD__ )
#define MM_THREADHANDOFF_TSAN 1
#elif defined( __has_feature )
#if __has_feature( thread_sanitizer )
#define MM_THREADHANDOFF_TSAN 1
#endif
#endif

#if defined( MM_THREADHANDOFF_TSAN )
#include <sanitizer/tsan_interface.h>
#endif

/**
 * @class ThreadHandOff
 * @brief Marks, for ThreadSanitizer, the hand-offs between threads that Qt orders out of its sight: a posted callable, a semaphore's wake.
 *
 * Qt's event queue orders a post before its run, and QSemaphore a release
 * before the acquire it wakes, with locks of their own, which a Qt library
 * built without the sanitizer hides from it: what one thread wrote and
 * the other reads is then reported as a race that is not there. Under the
 * sanitizer alone, these mark the order themselves; in every other build
 * they are nothing.
 *
 * - wrap(): a callable to post, marked handed over by its own copy or move
 *   into the queue and taken back before it runs and before it is
 *   destroyed: `QMetaObject::invokeMethod( target, ThreadHandOff::wrap(
 *   [ ... ]() { ... } ), Qt::QueuedConnection );`
 * - release() before a wake, acquire() after it, on the same mark (the
 *   semaphore's address).
 * - Mark: a mark of one hand-off's own, for the way back of a blocking
 *   call -- the call releases it last, the caller acquires it after the
 *   return.
 * - wrapTask(): wrap()'s form for a QtConcurrent::run() task that reports
 *   through a QPromise (its first argument): the task's arguments travel
 *   in its own copy, marked as wrap()'s are. The way back is a Mark the
 *   task releases after its last addResult() and the receiver acquires
 *   before reading a result (HandedFutureWatcher).
 *
 * **Deliberately one mark per hand-off**: a posted callable's own address
 * (Qt keeps it where it last moved it, so the release of that move and the
 * acquire of the run meet), a semaphore's own; an address shared between
 * unrelated hand-offs would order them all and hide a real race between
 * them.
 *
 * Only what is marked here is covered: Qt's own queued signals, whose
 * arguments Qt copies itself, are not.
 */
class ThreadHandOff final
{
public:
  ThreadHandOff() = delete;

  /** @brief A callable on its way to another thread: what wrap() returns. */
  template<typename Work>
  class Posted
  {
  public:
    /** @brief Takes the work to post: run with no arguments, its result dropped. */
    explicit Posted( Work work ) : m_work( std::move( work ) ) { release( this ); }

    Posted( const Posted& other ) : m_work( other.m_work ) { release( this ); }

    Posted( Posted&& other ) noexcept : m_work( std::move( other.m_work ) ) { release( this ); }

    Posted& operator=( const Posted& ) = delete;
    Posted& operator=( Posted&& ) = delete;

    /** @brief On whichever thread drops it: after the acquire, so a work destroyed unrun is ordered too. */
    ~Posted() { acquire( this ); }

    /** @brief Runs the work, after the acquire. Not a template: Qt reads a functor's arguments from its operator(). */
    void operator()()
    {
      acquire( this );
      (void)m_work();
    }

  private:
    Work m_work;
  };

  /**
   * @brief One hand-off's own address, where nothing else gives one: under the sanitizer a heap byte, unique while any copy lives.
   *
   * **Deliberately on the heap**: the sanitizer keeps an address's
   * orderings until its block is freed, so a stack address would hand a
   * later call the orderings of an earlier one. Elsewhere empty, every
   * call a no-op. Copyable, the copies sharing the byte.
   */
  class Mark
  {
  public:
#if defined( MM_THREADHANDOFF_TSAN )
    Mark() : mp_byte( std::make_shared<char>( 0 ) ) {}
    void release() const noexcept { ThreadHandOff::release( mp_byte.get() ); }
    void acquire() const noexcept { ThreadHandOff::acquire( mp_byte.get() ); }

  private:
    std::shared_ptr<char> mp_byte;
#else
    void release() const noexcept {}
    void acquire() const noexcept {}
#endif
  };

  /** @brief A QtConcurrent::run() task on its way to the pool, reporting through a Promise: what wrapTask() returns. */
  template<typename Promise, typename Work>
  class PostedTask
  {
  public:
    /** @brief Takes the work: called with the task's promise. */
    explicit PostedTask( Work work ) : m_work( std::move( work ) ) { release( this ); }

    PostedTask( const PostedTask& other ) : m_work( other.m_work ) { release( this ); }

    PostedTask( PostedTask&& other ) noexcept : m_work( std::move( other.m_work ) ) { release( this ); }

    PostedTask& operator=( const PostedTask& ) = delete;
    PostedTask& operator=( PostedTask&& ) = delete;

    /** @brief On whichever thread drops it: after the acquire, so a task destroyed unrun is ordered too. */
    ~PostedTask() { acquire( this ); }

    /** @brief Runs the work with the promise, after the acquire. Not a template: QtConcurrent reads the promise's type from it. */
    void operator()( Promise& promise )
    {
      acquire( this );
      m_work( promise );
    }

  private:
    Work m_work;
  };

  /** @brief work, marked for the post it is about to be handed to. */
  template<typename Work>
  [[nodiscard]] static Posted<Work> wrap( Work work ) { return Posted<Work>( std::move( work ) ); }

  /** @brief work, a task for QtConcurrent::run() taking a Promise& first, marked for its way to the pool. */
  template<typename Promise, typename Work>
  [[nodiscard]] static PostedTask<Promise, Work> wrapTask( Work work ) { return PostedTask<Promise, Work>( std::move( work ) ); }

  /** @brief Everything this thread wrote so far is ordered before an acquire() of the same mark on another. */
  static void release( const void* mark ) noexcept
  {
#if defined( MM_THREADHANDOFF_TSAN )
    __tsan_release( const_cast<void*>( mark ) );
#else
    (void)mark;
#endif
  }

  /** @brief What another thread wrote before its release() of the same mark is ordered before what follows here. */
  static void acquire( const void* mark ) noexcept
  {
#if defined( MM_THREADHANDOFF_TSAN )
    __tsan_acquire( const_cast<void*>( mark ) );
#else
    (void)mark;
#endif
  }
};

#endif // MM_THREADHANDOFF_H
