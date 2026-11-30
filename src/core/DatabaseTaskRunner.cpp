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

#include "DatabaseTaskRunner.h"
#include "DatabaseInterface.h"
#include "Log.h"
#include "ThreadHandOff.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QMutexLocker>

#include <algorithm>
#include <chrono>

namespace
{

/** ~5 minutes at TickManager's default 1000ms interval -- see onTickEvent()'s own doc comment on why this isn't every tick. */
constexpr int c_flushEveryNTicks = 300;

/**
 * From how many free pages a file's freed space is given back by passes of
 * their own right after the delete: 1,024 pages, 4 MiB at the 4 KB page.
 * Below it the pages wait for the next delete or the quit's vacuum: small,
 * frequent deletes reuse their own pages rather than moving pages back and
 * forth.
 */
constexpr qint64 c_reclaimInBackgroundFromPages = 1024;

}

DatabaseTaskRunner::DatabaseTaskRunner( std::shared_ptr<DatabaseInterface> backend, QObject* parent )
  : QObject( parent ),
    m_spBackend( std::move( backend ) ),
    m_deleteTaskLog( []() { return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count(); },
                     []() { return QDateTime::currentDateTime().toString( Qt::ISODate ); } )
{
  setObjectName( "DatabaseTaskRunner" );
  if( m_spBackend )
    m_spBackend->setDeleteTaskLog( &m_deleteTaskLog );
  m_cacheDatabase.setDeleteTaskLog( &m_deleteTaskLog );
}

DatabaseTaskRunner::~DatabaseTaskRunner()
{
  if( m_spBackend )
    m_spBackend->setDeleteTaskLog( nullptr ); // the backend may outlive this runner
}

void DatabaseTaskRunner::setDeleteLogMsecs( int msecs ) noexcept
{
  m_deleteTaskLog.setLogFromMsecs( msecs );
}

void DatabaseTaskRunner::logDeleteSummary()
{
  static_cast<void>( m_deleteTaskLog.summarizeNow() );
}

void DatabaseTaskRunner::executeTask( const std::function<void( DatabaseInterface* )>& task )
{
  if( task == nullptr )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "received an invalid null task";
    return;
  }

  if( m_spBackend == nullptr )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "cannot execute task because backend is null";
    return;
  }

  if( !m_backendOpened )
  {
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "skips a task: this start did not open the database";
    return;
  }

  QElapsedTimer clock;
  clock.start();
  drainWrites(); // every write posted before this task is committed first
  const qint64 drain_msecs = clock.restart();
  task( m_spBackend.get() );
  const qint64 run_msecs = clock.elapsed();
  // What a read waits for during a burst of writes: from the named threshold, every task at 0.
  if( drain_msecs + run_msecs >= m_slowTaskLogMsecs.load() )
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "a task waited" << drain_msecs << "ms for the writes before it and ran" << run_msecs << "ms";
  startFreePagePassesIfDue();
}

void DatabaseTaskRunner::executeLifecycleTask( const std::function<void( DatabaseInterface* )>& task )
{
  if( task == nullptr || m_spBackend == nullptr )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "cannot execute a lifecycle task: null task or backend";
    return;
  }

  drainWrites(); // what is in the lane keeps its place, refused or committed
  task( m_spBackend.get() );
  startFreePagePassesIfDue(); // the open: what a session ended before giving back
}

bool DatabaseTaskRunner::snapshotInto( const QString& main_target, const QString& cache_target, bool* cache_copied )
{
  if( cache_copied != nullptr )
    *cache_copied = false;

  if( m_spBackend == nullptr || !m_backendOpened )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "cannot copy the databases: this start did not open them";
    return false;
  }

  QElapsedTimer clock;
  clock.start();
  drainWrites(); // every write posted before the copy is in it
  if( !m_spBackend->snapshotInto( main_target ) )
    return false;

  if( m_cacheDatabase.isOpen() )
  {
    if( !m_cacheDatabase.snapshotInto( cache_target ) )
    {
      QFile::remove( main_target );
      return false;
    }
    if( cache_copied != nullptr )
      *cache_copied = true;
  }

  qCDebug( lcDatabase ) << qPrintable( objectName() ) << "copied the databases in" << clock.elapsed() << "ms";
  return true;
}

void DatabaseTaskRunner::setBackendOpened( bool opened ) noexcept
{
  m_backendOpened = opened;
}

void DatabaseTaskRunner::postWrite( std::function<void( DatabaseInterface* )> write, std::function<void( bool committed )> after_commit )
{
  if( write == nullptr )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "received an invalid null write";
    return;
  }

  // **Deliberately marked twice**: the write's own mark orders what the
  // posting thread did before it with its run, whichever drain takes it
  // (a drain already posted, or a task's), and the drain's post is
  // marked like every post of ours.
  DatabaseWrite queued_write{ std::move( write ), std::move( after_commit ), ThreadHandOff::Mark() };
  queued_write.queued.release();

  QMutexLocker locker( &m_writeLaneMutex );
  m_writeLane.append( std::move( queued_write ) );
  if( m_drainPosted )
    return;

  m_drainPosted = true;
  QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this ]() { onDrainPosted(); } ), Qt::QueuedConnection );
}

void DatabaseTaskRunner::setWriteBatching( bool batch_writes, int max_writes ) noexcept
{
  m_batchWrites = batch_writes;
  m_batchMaxWrites = std::max( 1, max_writes );
}

void DatabaseTaskRunner::setSlowTaskLogMsecs( int msecs ) noexcept
{
  m_slowTaskLogMsecs = std::max( 0, msecs );
}

int DatabaseTaskRunner::writeBatchCount() const noexcept
{
  return m_writeBatchCount;
}

void DatabaseTaskRunner::onDrainPosted()
{
  {
    QMutexLocker locker( &m_writeLaneMutex );
    m_drainPosted = false;
  }

  if( !commitOneBatch() )
    return;

  // More left: one more drain behind whatever else is queued, so a long
  // lane never holds the thread's other events back.
  QMutexLocker locker( &m_writeLaneMutex );
  if( m_writeLane.isEmpty() || m_drainPosted )
    return;
  m_drainPosted = true;
  QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this ]() { onDrainPosted(); } ), Qt::QueuedConnection );
}

void DatabaseTaskRunner::drainWrites()
{
  while( commitOneBatch() )
  {
  }
}

bool DatabaseTaskRunner::commitOneBatch()
{
  QList<DatabaseWrite> batch;
  {
    QMutexLocker locker( &m_writeLaneMutex );
    if( m_writeLane.isEmpty() )
      return false;

    const qsizetype taken = std::min<qsizetype>( m_writeLane.size(), m_batchWrites ? m_batchMaxWrites.load() : 1 );
    batch = m_writeLane.mid( 0, taken );
    m_writeLane.remove( 0, taken );
  }

  for( const DatabaseWrite& write : std::as_const( batch ) )
    write.queued.acquire();

  if( m_spBackend == nullptr || !m_backendOpened )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "cannot write" << batch.size() << "change(s):"
                            << ( m_spBackend == nullptr ? "the backend is null" : "this start did not open the database" );
    for( const DatabaseWrite& write : std::as_const( batch ) )
    {
      if( write.afterCommit )
        write.afterCommit( false );
    }
    return true;
  }

  // **Deliberately all or nothing**: one transaction, one commit, and
  // each outcome told only after it. A database that cannot open one (it
  // is closed) leaves each write to its own statements, told as done.
  DatabaseInterface* backend = m_spBackend.get();
  QElapsedTimer clock;
  clock.start();
  const bool in_transaction = backend->beginWriteBatch();
  for( const DatabaseWrite& write : std::as_const( batch ) )
    write.write( backend );
  const bool committed = in_transaction ? backend->commitWriteBatch() : true;
  ++m_writeBatchCount;
  backend->settleOwedCheckpoint(); // a delete inside the batch could not empty the WAL before its commit
  const qint64 commit_msecs = clock.elapsed();
  if( commit_msecs >= m_slowTaskLogMsecs.load() )
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "a batch of" << batch.size() << "write(s) took" << commit_msecs << "ms";

  for( const DatabaseWrite& write : std::as_const( batch ) )
  {
    if( write.afterCommit )
      write.afterCommit( committed );
  }
  startFreePagePassesIfDue();
  return true;
}

void DatabaseTaskRunner::executeCacheTask( const std::function<void( DatabaseCache* )>& task )
{
  if( task == nullptr )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "received an invalid null cache task";
    return;
  }

  // beecache.db goes with beebeep.db: opened only once it is, never written beside a refused one.
  if( !m_backendOpened )
  {
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "skips a cache task: this start did not open the database";
    return;
  }

  QElapsedTimer clock;
  clock.start();
  task( &m_cacheDatabase );
  const qint64 run_msecs = clock.elapsed();
  if( run_msecs >= m_slowTaskLogMsecs.load() )
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "a cache task ran" << run_msecs << "ms";
  startFreePagePassesIfDue();
}

bool DatabaseTaskRunner::isFreePagePassRunning( Store store ) const noexcept
{
  return m_freePagePasses[ static_cast<int>( store ) ].running;
}

void DatabaseTaskRunner::startFreePagePassesIfDue()
{
  if( m_spBackend == nullptr || !m_backendOpened )
    return;

  for( const Store store : { Store::Main, Store::Cache } )
  {
    FreePagePasses& passes = m_freePagePasses[ static_cast<int>( store ) ];
    if( passes.running || freePagesLeft( store ) <= c_reclaimInBackgroundFromPages )
      continue;
    passes = FreePagePasses{};
    passes.running = true;
    passes.clock.start();
    passes.walPeakBytes = walFileSize( store );
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "gives back" << freePagesLeft( store ) << "free page(s) of" << storeName( store ) << "in passes of their own"
                          << ( m_spBackend->isWriteDegraded() ? "-- low disk: the WAL emptied first and after every pass" : "" );
    postFreePagePass( store );
  }
}

void DatabaseTaskRunner::postFreePagePass( Store store )
{
  QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this, store ]() { runFreePagePass( store ); } ), Qt::QueuedConnection );
}

void DatabaseTaskRunner::runFreePagePass( Store store )
{
  FreePagePasses& passes = m_freePagePasses[ static_cast<int>( store ) ];
  if( !passes.running )
    return;
  if( m_spBackend == nullptr || !m_backendOpened || ( store == Store::Cache && !m_cacheDatabase.isOpen() ) )
  {
    passes.running = false; // closed meanwhile: the quit's vacuum, or the next start, takes what is left
    return;
  }

  QElapsedTimer clock;
  clock.start();
  drainWrites(); // a pass is a task: what was posted before it is committed first

  // **Under low disk, never above where it started**: a pass writes the
  // pages it moves into the WAL before the file can shrink, so the WAL is
  // emptied first and after every pass -- the use goes up by one pass at
  // most, then only down. A WAL a reader keeps busy waits for a later tick
  // rather than a pass written on top of it.
  const bool low_disk = m_spBackend->isWriteDegraded();
  if( low_disk && !passes.walEmptiedFirst )
  {
    if( !emptyWal( store ) )
    {
      passes.waitsForTick = true;
      return;
    }
    passes.walEmptiedFirst = true;
  }

  const qint64 left = reclaimOnePass( store );
  ++passes.count;
  passes.walPeakBytes = std::max( passes.walPeakBytes, walFileSize( store ) );
  if( left < 0 )
  {
    qCWarning( lcDatabase ) << qPrintable( objectName() ) << "stopped giving back the free pages of" << storeName( store ) << "after" << passes.count << "pass(es)";
    passes.running = false;
    return;
  }
  if( low_disk && !emptyWal( store ) )
  {
    passes.waitsForTick = true;
    passes.workMsecs += clock.elapsed();
    return;
  }

  passes.workMsecs += clock.elapsed();
  if( clock.elapsed() >= m_slowTaskLogMsecs.load() )
    qCDebug( lcDatabase ) << qPrintable( objectName() ) << "a free-page pass of" << storeName( store ) << "ran" << clock.elapsed() << "ms," << left << "left";
  if( left > 0 )
  {
    postFreePagePass( store );
    return;
  }

  // **One TRUNCATE at the end, switch on or off**: the passes' own frames leave the WAL, its file back to nothing.
  const bool emptied = emptyWal( store );
  passes.running = false;
  qCDebug( lcDatabase ) << qPrintable( objectName() ) << "gave back the free pages of" << storeName( store ) << "in" << passes.count << "pass(es),"
                        << passes.workMsecs << "ms of work over" << passes.clock.elapsed() << "ms; the WAL's peak" << passes.walPeakBytes << "bytes,"
                        << ( emptied ? "now emptied" : "busy: trimmed at its next reset" );
}

qint64 DatabaseTaskRunner::freePagesLeft( Store store ) const
{
  return store == Store::Main ? m_spBackend->freePagesLeft() : m_cacheDatabase.freePagesLeft();
}

qint64 DatabaseTaskRunner::reclaimOnePass( Store store )
{
  return store == Store::Main ? m_spBackend->reclaimOnePass() : m_cacheDatabase.reclaimOnePass();
}

bool DatabaseTaskRunner::emptyWal( Store store )
{
  return store == Store::Main ? m_spBackend->emptyWal() : m_cacheDatabase.emptyWal();
}

qint64 DatabaseTaskRunner::walFileSize( Store store ) const
{
  return store == Store::Main ? m_spBackend->walFileSize() : m_cacheDatabase.walFileSize();
}

const char* DatabaseTaskRunner::storeName( Store store ) noexcept
{
  return store == Store::Main ? "beebeep.db" : "beecache.db";
}

void DatabaseTaskRunner::onTickEvent()
{
  static_cast<void>( m_deleteTaskLog.summarizeIfDue() ); // once a day of the monotonic clock

  // Passes a busy WAL held back under low disk: a reader is likely done by now.
  for( const Store store : { Store::Main, Store::Cache } )
  {
    FreePagePasses& passes = m_freePagePasses[ static_cast<int>( store ) ];
    if( passes.running && passes.waitsForTick )
    {
      passes.waitsForTick = false;
      postFreePagePass( store );
    }
  }

  if( ++m_tickCounter < c_flushEveryNTicks )
    return;

  m_tickCounter = 0;

  if( m_spBackend == nullptr || !m_backendOpened )
    return;

  drainWrites(); // a flush writes after what was posted before it
  // A reader busy at the delete (the history search) is likely done by now.
  m_spBackend->settleOwedCheckpoint();
  m_cacheDatabase.settleOwedCheckpoint();

  const DatabaseFlushResult result = m_spBackend->reevaluateDiskSpaceAndFlushPendingWrites();
  if( result.justEnteredDegradedMode || result.justRecovered || !result.flushedChatMessages.isEmpty() )
    emit pendingWritesFlushed( result );
}
