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


#ifndef MM_DELETETASKLOG_H
#define MM_DELETETASKLOG_H

#include <QString>

#include <atomic>
#include <functional>
#include <optional>

/**
 * @class DeleteTaskLog
 * @brief What the database thread's deletes cost: one Info line for a delete that is big or slow, and one summary a day.
 *
 * Told by DeleteMeasure at the end of every delete task -- a
 * conversation, one message, a 5.x archive, a voice note, the start's
 * sweep of the vault -- what it measured: the rows, the task's
 * milliseconds, the pages it freed, the switch "Always delete data
 * securely", and the WAL before the statement, at its peak (right after
 * it, before any checkpoint) and after the task's own pass.
 *
 * **The log never grows with ordinary use**: a delete is written at Info
 * only when it took at least logFromMsecs() (`deleteLogMsecs`, 100 ms by
 * default; 0 writes every one) or freed at least c_bigDeletePages; one
 * message deleted normally writes nothing. Every delete counts in the
 * summary: tasks, milliseconds in all and the longest, pages freed, one
 * Info line once c_summaryEveryMsecs of the monotonic clock passed since
 * the last one (on the database thread's tick), or at a stop if that
 * comes first; a span with no delete writes none. Then the counters
 * start again. A tester's log so holds the overall picture at one line
 * a day.
 *
 * **Deliberately the monotonic clock**, which does not count a suspend
 * on Linux: on a laptop "a day" can be several calendar days. That is
 * fine, never to be "fixed" to the wall clock (which may be wrong, or
 * set back): the summary names its start in wall time, only to be read.
 *
 * **Kinds and numbers only**: never a chat's name, a user, a uuid, a
 * path or a file name -- logs are what testers send.
 *
 * **One thread**: the main file's and the cache's connections both run
 * their tasks on the database thread (DatabaseTaskRunner's executeTask()
 * and executeCacheTask() share it), so the counters take no lock; only
 * the threshold, set from any thread, is atomic.
 */
class DeleteTaskLog
{
public:
  /** @brief What a delete task removed. */
  enum class Kind
  {
    Conversation, /**< Delete conversation: a chat's messages and their transfers. */
    Message,      /**< One message deleted for me, with its transfers. */
    Archive,      /**< A 5.x archive, from beecache.db. */
    VoiceNote,    /**< A voice note's vault entry no transfer names any more. */
    VaultSweep    /**< The start's sweep: vault entries and thumbnails no row names. */
  };

  /** @brief One delete task, as measured. */
  struct Measured
  {
    Kind kind{ Kind::Message };
    qint64 rows{ 0 };          /**< What the task removed, in its kind's unit. */
    qint64 msecs{ 0 };         /**< From before its statement to the end of its own pass. */
    qint64 pagesFreed{ 0 };    /**< The freelist's growth over the statement. */
    bool secureDelete{ false };
    qint64 walBeforeBytes{ 0 };
    qint64 walPeakBytes{ 0 };  /**< Right after the statement, before any checkpoint: a WAL only grows until one. */
    qint64 walAfterBytes{ 0 };
  };

  /** @brief The deletes since the last summary. */
  struct Summary
  {
    qint64 tasks{ 0 };
    qint64 totalMsecs{ 0 };
    qint64 longestMsecs{ 0 };
    qint64 pagesFreed{ 0 };
    bool secureDelete{ false }; /**< The switch at the last delete. */
    QString sinceWallTime;      /**< When the span began, in wall time: only to be read. */
  };

  /** Milliseconds on a monotonic clock -- QElapsedTimer in production, a counter in tests. */
  using MonotonicClock = std::function<qint64()>;
  /** The wall time the summary names its start by, as text. */
  using WallClock = std::function<QString()>;

  /** A delete that freed this many pages (4 MB at the 4 KB page) is written whatever its time. */
  static constexpr qint64 c_bigDeletePages = 1024;
  /** The span of one summary, on the monotonic clock. */
  static constexpr qint64 c_summaryEveryMsecs = 24LL * 60 * 60 * 1000;

  /**
   * @brief Starts the first span now.
   * @param monotonic_msecs The clock spans are measured on.
   * @param wall_time The wall time a span's start is named by.
   */
  DeleteTaskLog( MonotonicClock monotonic_msecs, WallClock wall_time );

  DeleteTaskLog( const DeleteTaskLog& ) = delete;
  DeleteTaskLog& operator=( const DeleteTaskLog& ) = delete;
  DeleteTaskLog( DeleteTaskLog&& ) = delete;
  DeleteTaskLog& operator=( DeleteTaskLog&& ) = delete;

  /** @brief From how many ms a delete is written; below 0 reads as 0, which writes every one. Callable from any thread. */
  void setLogFromMsecs( int msecs ) noexcept;

  /** @brief See setLogFromMsecs(). */
  [[nodiscard]] int logFromMsecs() const noexcept;

  /**
   * @brief Counts one delete, and writes it at Info when it is big or slow.
   * @return True when it was written.
   */
  bool note( const Measured& measured );

  /**
   * @brief On the tick: writes the summary and starts a new span when c_summaryEveryMsecs passed since this one began.
   * @return The summary written; none when the span is not over or held no delete (a new span starts all the same).
   */
  std::optional<Summary> summarizeIfDue();

  /**
   * @brief At a stop: writes the summary of the span so far and starts a new one.
   * @return The summary written; none when the span held no delete.
   */
  std::optional<Summary> summarizeNow();

  /** @brief The last delete note() was told, whether written or not -- for the tests. */
  [[nodiscard]] inline const std::optional<Measured>& lastNoted() const noexcept { return m_lastNoted; }

  /** @brief The line note() writes for measured. */
  [[nodiscard]] static QString lineFor( const Measured& measured );

  /** @brief The line a summary writes. */
  [[nodiscard]] static QString lineFor( const Summary& summary );

  /** @brief The word of kind in a line. */
  [[nodiscard]] static const char* kindName( Kind kind ) noexcept;

private:
  /** @brief Writes the span's summary if it held a delete, then starts a new span. */
  std::optional<Summary> closeSpan();

  MonotonicClock m_now;
  WallClock m_wallTime;
  std::atomic<int> m_logFromMsecs{ 100 };
  Summary m_span;
  qint64 m_spanStartedAt{ 0 };
  std::optional<Measured> m_lastNoted;
};

#endif // MM_DELETETASKLOG_H
