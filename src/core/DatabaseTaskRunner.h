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

#ifndef MM_DATABASETASKRUNNER_H
#define MM_DATABASETASKRUNNER_H

#include "DatabaseCache.h"
#include "DatabaseFlushResult.h"
#include "DatabaseWrite.h"
#include "DeleteTaskLog.h"

#include <QElapsedTimer>
#include <QList>
#include <QMutex>
#include <QObject>
#include <array>
#include <atomic>
#include <functional>
#include <memory>

class DatabaseInterface;

/**
 * @class DatabaseTaskRunner
 * @brief Worker object running in a dedicated QThread to execute storage tasks asynchronously.
 *
 * This class accepts std::function tasks dispatched from the public Database facade and
 * executes them sequentially against a shared DatabaseInterface instance.
 *
 * **Writes go through a lane, committed together** (postWrite()): what is
 * queued when the thread becomes free is drained in one transaction --
 * one fsync, the same `synchronous` -- and each write's outcome is told
 * only after that commit. Nothing is waited for on purpose: no timer, a
 * write posted during a commit simply joins the next drain. **Every plain
 * task drains the lane first**, so a read always sees every write posted
 * before it and a write left as a task keeps its place: the posting order
 * holds by construction.
 */
class DatabaseTaskRunner : public QObject
{
  Q_OBJECT
public:
  /**
   * @brief Constructs the runner, binding it to the storage backend it will execute tasks against.
   * @param backend Shared storage backend; tasks receive a raw pointer to it.
   * @param parent Optional QObject parent.
   */
  explicit DatabaseTaskRunner( std::shared_ptr<DatabaseInterface> backend, QObject* parent = nullptr );

  /**
   * @brief Destroys the runner. Does not close the backend, which may still be shared elsewhere; takes its delete log back from it.
   */
  ~DatabaseTaskRunner() override;

  /**
   * @brief Queues one write in the lane, in posting order; callable from any thread.
   *
   * The first write into an empty lane posts one drain to this object's
   * thread. after_commit (optional) runs there once the transaction holding
   * the write is committed -- the only place an outcome may be posted on.
   * @param write The write, run on the database thread inside the drain's transaction.
   * @param after_commit Told whether that transaction is durable.
   */
  void postWrite( std::function<void( DatabaseInterface* )> write, std::function<void( bool committed )> after_commit = {} );

  /**
   * @brief How the lane commits: batching on (one transaction per drain, at most max_writes each) or off (one commit per write). Callable from any thread; the next drain reads it.
   * @param batch_writes True to batch.
   * @param max_writes The most writes in one transaction; below 1 reads as 1.
   */
  void setWriteBatching( bool batch_writes, int max_writes ) noexcept;

  /**
   * @brief From how many ms the database thread's work is logged: a task's wait for the writes before it plus its own run (both numbers), a batch of the write lane, a cache task; 0 logs all of it. Callable from any thread.
   * @param msecs Below 0 reads as 0.
   */
  void setSlowTaskLogMsecs( int msecs ) noexcept;

  /**
   * @brief From how many ms a delete task is written at Info (DeleteTaskLog; it is written too when it freed 1,024 pages or more); 0 writes every one. Callable from any thread.
   * @param msecs Below 0 reads as 0.
   */
  void setDeleteLogMsecs( int msecs ) noexcept;

  /** @brief Writes the summary of the deletes since the last one (DeleteTaskLog::summarizeNow()) -- at a stop, whatever its reason. Call on this object's thread. */
  void logDeleteSummary();

  /** @brief The deletes' log, for the tests. */
  [[nodiscard]] inline DeleteTaskLog& deleteTaskLog() noexcept { return m_deleteTaskLog; }

  /** @brief How many transactions the lane has committed (or tried to) since it was built -- for the tests that count commits. */
  [[nodiscard]] int writeBatchCount() const noexcept;

  /**
   * @brief Whether this start opened the backend: the one test every task, write and flush passes.
   *
   * **Deliberately one gate for all of them**: a database the open refused
   * (a newer build's, another password's, one that cannot be used here)
   * is never written, whoever posted what -- a sweep of a new day, a
   * write already in the lane, the periodic flush. While false, a task is
   * skipped, a write is told not committed, the flush does nothing; only
   * executeLifecycleTask() runs. True for a runner built over a backend
   * opened elsewhere; the host sets it false before its thread starts and
   * from the open's own result on the database thread.
   * @param opened True once the backend is open for this start.
   */
  void setBackendOpened( bool opened ) noexcept;

  /**
   * @brief Copies beebeep.db and beecache.db at one moment, for a backup: the lane drained, then DatabaseInterface::snapshotInto() and DatabaseCache::snapshotInto().
   *
   * **One moment by construction**: the two copies run back to back on
   * this thread, so no task, write or flush can come between them, and
   * every write posted before the call is in both. A write posted
   * meanwhile waits in the lane, for as long as the copies take. Call on
   * this object's thread (from another one, a blocking queued call).
   * Refused, like every task, when this start did not open the backend.
   * A beecache.db this start could not open is not copied: the main copy
   * still counts and cache_copied says so.
   * @param main_target beebeep.db's copy: a file that does not exist yet.
   * @param cache_target beecache.db's copy: a file that does not exist yet.
   * @param cache_copied Optional: set true when beecache.db was copied.
   * @return True when beebeep.db's copy, and beecache.db's when open, are whole; false otherwise, with neither target left.
   */
  [[nodiscard]] bool snapshotInto( const QString& main_target, const QString& cache_target, bool* cache_copied = nullptr );

  /** @brief The two files whose freed pages are given back: beebeep.db and beecache.db. */
  enum class Store
  {
    Main = 0,
    Cache = 1
  };

  /** @brief Whether free-page passes of their own are running for store now (startFreePagePassesIfDue()) -- for the tests. */
  [[nodiscard]] bool isFreePagePassRunning( Store store ) const noexcept;

public slots:
  /**
   * @brief Executes a thread-safe task against the assigned storage backend, after draining the write lane.
   * @param task A callable function receiving the DatabaseInterface pointer.
   */
  void executeTask( const std::function<void( DatabaseInterface* )>& task );

  /**
   * @brief Runs a task whether or not the backend is open (setBackendOpened()): the open itself, its verdict, the close -- never a write of data.
   * @param task A callable function receiving the DatabaseInterface pointer.
   */
  void executeLifecycleTask( const std::function<void( DatabaseInterface* )>& task );

  /**
   * @brief Executes a thread-safe task against this runner's own, directly-owned DatabaseCache.
   *
   * Deliberately a second, independent database on the same thread as
   * the main backend above, not a second task runner/thread:
   * cache-database operations are infrequent (once per voice message
   * send/receive completion, never a hot per-tick path), so sharing this
   * thread costs nothing while saving a whole extra QThread. Owned
   * directly (not shared_ptr) since nothing outside this runner ever
   * needs to reach it.
   * @param task A callable function receiving the DatabaseCache pointer.
   */
  void executeCacheTask( const std::function<void( DatabaseCache* )>& task );

  /**
   * @brief Counts ticks and, every c_flushEveryNTicks (see DatabaseTaskRunner.cpp), re-checks disk space and flushes any deferred writes.
   *
   * Wired directly from TickManager::tickEvent (see ServiceHost::start()) --
   * runs on this object's own thread via Qt's ordinary AutoConnection
   * thread marshaling, the same precedent already established for
   * NetworkManager::onTickEvent(). Deliberately not a check on every tick:
   * re-attempting a whole pending backlog per tick would defeat the point
   * of deferring in the first place. The same sweep settles a checkpoint
   * a busy reader kept owed (DatabaseConnection::settleOwedCheckpoint()),
   * on both files; a write batch's commit settles the main file's too.
   * Every tick, before that count: free-page passes a busy WAL held back
   * under low disk go on (runFreePagePass()).
   */
  void onTickEvent();

signals:
  /**
   * @brief Emitted after onTickEvent()'s periodic sweep, only when something actually changed (a tier transition, or at least one flushed chat message).
   * @param result What changed -- see DatabaseFlushResult's own doc comment.
   */
  void pendingWritesFlushed( const DatabaseFlushResult& result );

private:
  /** @brief The posted drain: one transaction's worth of the lane, then one more drain posted when writes are left. */
  void onDrainPosted();

  /** @brief Drains the whole lane now, one transaction after another -- before any plain task runs. */
  void drainWrites();

  /**
   * @brief Takes up to one transaction's worth of writes off the lane and commits them.
   * @return False when the lane was empty.
   */
  bool commitOneBatch();

  /**
   * @brief After every task, write batch and cache task: a file with more than c_reclaimInBackgroundFromPages free starts passes of their own.
   *
   * **One place for every delete**: a delete gives back one pass itself
   * (reclaimFreedPages( 0 ), its switch's checkpoint with it) and leaves
   * the rest counted on the connection (freePagesLeft(), no statement);
   * this reads that count, so no delete has to ask for the passes. Each
   * pass is its own event on this thread, queued behind whatever waits:
   * reads, the write lane and the cache's work run between passes. One
   * series per file at a time; a delete meanwhile only lengthens it.
   */
  void startFreePagePassesIfDue();

  /** @brief Queues store's next pass behind what is already queued. */
  void postFreePagePass( Store store );

  /** @brief One pass (reclaimOnePass()); then the next queued, or at the end one TRUNCATE checkpoint. Under low disk the WAL emptied first and after each pass. */
  void runFreePagePass( Store store );

  [[nodiscard]] qint64 freePagesLeft( Store store ) const;
  [[nodiscard]] qint64 reclaimOnePass( Store store );
  [[nodiscard]] bool emptyWal( Store store );
  [[nodiscard]] qint64 walFileSize( Store store ) const;
  [[nodiscard]] static const char* storeName( Store store ) noexcept;

  /** One file's series of free-page passes. */
  struct FreePagePasses
  {
    bool running = false;
    bool walEmptiedFirst = false; ///< under low disk: the WAL emptied before the first pass
    bool waitsForTick = false; ///< under low disk: a busy WAL, resumed by the next tick
    int count = 0;
    qint64 workMsecs = 0;
    qint64 walPeakBytes = 0;
    QElapsedTimer clock;
  };

  std::shared_ptr<DatabaseInterface> m_spBackend;
  DatabaseCache m_cacheDatabase;
  /** What every delete on either file costs; both connections run on this thread, so it takes no lock. */
  DeleteTaskLog m_deleteTaskLog;

  /** Guards m_writeLane and m_drainPosted: postWrite() runs on the posting thread. */
  QMutex m_writeLaneMutex;
  /** The writes posted and not taken by a drain yet, oldest first. */
  QList<DatabaseWrite> m_writeLane;
  /** True while a drain is posted and has not run yet: one is enough, however many writes join. */
  bool m_drainPosted = false;

  /** See setBackendOpened(). */
  std::atomic<bool> m_backendOpened{ true };
  std::atomic<bool> m_batchWrites{ true };
  std::atomic<int> m_batchMaxWrites{ 500 };
  std::atomic<int> m_slowTaskLogMsecs{ 1000 };
  std::atomic<int> m_writeBatchCount{ 0 };

  /** Ticks seen so far since the last flush attempt -- see onTickEvent(). */
  int m_tickCounter = 0;

  /** Indexed by Store. */
  std::array<FreePagePasses, 2> m_freePagePasses;
};

#endif // MM_DATABASETASKRUNNER_H
