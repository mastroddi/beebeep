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

#ifndef MM_DATABASECONNECTION_H
#define MM_DATABASECONNECTION_H

#include "DeleteMeasure.h"
#include "DeleteTaskLog.h"

#include <QByteArray>
#include <QSqlDatabase>
#include <QString>

/**
 * @class DatabaseConnection
 * @brief Owns one named QSqlDatabase connection to one database file, plus reads/writes of that file's key/value metadata table.
 *
 * Composed into DatabaseMain (`beebeep.db`) and DatabaseCache
 * (`beecache.db`) rather than inherited. **Deliberately knows nothing
 * about encryption** (DatabaseCipher's job) or about any table other than
 * the meta one: each owner still creates its own schema, including its own
 * meta table, and runs its own queries through database().
 *
 * **SQLite-specific for now, on purpose**: the `QSQLITE` driver and the
 * WAL/incremental-auto-vacuum PRAGMAs live in open(), and writeMetaValue()
 * uses `INSERT OR REPLACE`. Those are exactly what a future per-engine
 * dialect takes over -- not abstracted before a second engine exists to
 * design it against.
 *
 * Used from one thread only -- the one that opened it -- like the
 * QSqlDatabase it wraps: the database thread for its owners, a pool
 * thread for a reader opened with openForReading().
 */
class DatabaseConnection
{
public:
  /**
   * @brief Outcome of readMetaValue(), keeping "not stored yet" apart from a real query failure.
   */
  enum class MetaRead
  {
    Found,    /**< A value exists under that key; out_value holds it. */
    NotFound, /**< The query ran and no row has that key -- e.g. a brand-new file. */
    Error     /**< The connection is closed or the query failed; nothing can be concluded. */
  };

  /**
   * @brief How a file keeps a write's undo or redo while the write is in progress.
   */
  enum class Journal
  {
    WriteAhead, /**< WAL: readers never wait for the writer; needs memory shared through the `-shm` file. */
    Rollback    /**< DELETE: a reader's read holds a writer's commit up; nothing shared but the file's locks. */
  };

  /**
   * @brief The journal a file at db_path takes: Rollback on another computer's volume, else WriteAhead.
   *
   * **Decided by the volume, never by a PRAGMA's answer**: on a mapped
   * network drive SQLite accepts `journal_mode=WAL` and fails only at the
   * first write, an I/O error on the `-shm` file's mapped memory; WAL needs
   * that memory shared, which SQLite does not support on a network
   * filesystem at all.
   * @param db_path The file's path; ":memory:" or empty is WriteAhead.
   */
  [[nodiscard]] static Journal journalFor( const QString& db_path );

  /**
   * @brief Reserves a unique QSqlDatabase connection name for this instance.
   * @param connection_name_prefix Tells connections apart in Qt's registry and in logs (e.g. "MMDatabSQL", "MMCacheSQL") -- cosmetic only.
   */
  explicit DatabaseConnection( const QString& connection_name_prefix );

  /** @brief Closes the connection, if still open, and removes it from Qt's registry. */
  ~DatabaseConnection();

  DatabaseConnection( const DatabaseConnection& ) = delete;
  DatabaseConnection& operator=( const DatabaseConnection& ) = delete;
  DatabaseConnection( DatabaseConnection&& ) = delete;
  DatabaseConnection& operator=( DatabaseConnection&& ) = delete;

  /**
   * @brief Opens (creating if needed) the database file at db_path on the calling thread, and applies the journal (journalFor()), incremental auto-vacuum and foreign keys.
   *
   * A no-op success if already open. Creates no table -- the owner's own
   * schema setup runs right after this returns true.
   * @param db_path Path to the database file (":memory:" for tests).
   * @return True if the connection is open; false on a genuine open failure.
   */
  [[nodiscard]] bool open( const QString& db_path );

  /**
   * @brief open() with the journal given rather than journalFor()'s: a test's way to put a file on a network volume.
   *
   * **Rollback opens a file already in WAL too** (one moved to a share):
   * `locking_mode=EXCLUSIVE` comes first, so SQLite reads its WAL through
   * private memory instead of mapping `-shm`, and `journal_mode=DELETE`
   * folds the WAL's frames into the file; `locking_mode=NORMAL` and a read
   * then give the exclusive lock back, so the read-only search connection
   * may open beside it.
   */
  [[nodiscard]] bool open( const QString& db_path, Journal journal );

  /**
   * @brief Opens an existing database file at db_path read-only, on the calling thread: a second reader beside the file's writer.
   *
   * A no-op success if already open. **Deliberately not open() on a
   * second connection**: its `auto_vacuum` PRAGMA asks for the write lock
   * even when the mode is already the file's, so while the writer is
   * inside a write it waits SQLite's whole busy timeout (5 s in Qt's
   * driver) and then fails as "database is locked". None of open()'s
   * PRAGMAs is needed here: the journal and auto-vacuum modes are
   * properties the writer already gave the file, and foreign keys act on
   * writes only. **Read-only, not just careful**: a missing file is never
   * created (SQLite answers an error), and nothing this connection runs
   * can change the file. In WAL mode it never waits for the writer nor
   * holds it up; each read sees the file as it was when that read began.
   * Under the rollback journal its read holds a writer's commit up until
   * the read ends (the busy timeout, 5 s, at most): keep each read short.
   * @param db_path Path to an existing database file.
   * @return True if the connection is open; false when the file is missing or cannot be read.
   */
  [[nodiscard]] bool openForReading( const QString& db_path );

  /** @brief Closes the connection and removes it from Qt's registry, if still present. */
  void close();

  /** @brief True while the underlying connection is open. */
  [[nodiscard]] bool isOpen() const;

  /**
   * @brief The underlying connection, for the owner's own queries.
   * @return A closed/invalid handle if never opened or already closed -- every caller already checks isOpen() on it.
   */
  [[nodiscard]] QSqlDatabase database() const;

  /** @brief The path passed to the last successful open(); empty before that or after close(). */
  [[nodiscard]] QString databasePath() const;

  /** @brief The unique name this connection is registered under in QSqlDatabase -- what a DatabaseSavepoint is opened on. */
  [[nodiscard]] inline const QString& connectionName() const noexcept { return m_connectionName; }

  /**
   * @brief Reads one value from a key/value metadata table (schema: `key TEXT PRIMARY KEY, value BLOB NOT NULL`).
   * @param table The meta table name, already created by the owner's schema (e.g. "db_meta").
   * @param key The key to look up.
   * @param out_value Set to the stored bytes on MetaRead::Found; left untouched otherwise.
   * @return See MetaRead.
   */
  [[nodiscard]] MetaRead readMetaValue( const QString& table, const QString& key, QByteArray& out_value ) const;

  /**
   * @brief Checks whether table has column -- the test behind an in-place schema step.
   *
   * **Deliberately a column check, not a schema version number**: each
   * such step stays idempotent on its own, so a database is safe to open
   * whatever build last touched it, and no version marker has to be kept
   * in step.
   * @param db An open connection.
   * @param table The table asked about.
   * @param column The column looked for.
   * @param out_has_column Set to the answer when the columns could be read.
   * @return False if the table's columns could not be read.
   */
  [[nodiscard]] static bool readHasColumn( QSqlDatabase& db, const QString& table, const QString& column, bool& out_has_column );

  /**
   * @brief Inserts or replaces one value in a key/value metadata table.
   * @return True if the row was written.
   */
  [[nodiscard]] bool writeMetaValue( const QString& table, const QString& key, const QByteArray& value );

  /**
   * @brief Gives the pages a delete freed back to the file system, in bounded passes, for at most max_msecs.
   *
   * **A pass is bounded** (c_vacuumPagesPerPass, one megabyte at the 4 KB
   * page, about 20 ms on a laptop's disk): each pass is a short pause of
   * the database thread, which the message writes share; with max_msecs 0 exactly one pass runs,
   * otherwise passes follow each other until the freelist is empty or the
   * time is spent, and what is left waits for the next call. A file not
   * opened in incremental mode (one created before that mode was set)
   * has nothing on its freelist to give back: the pass is a no-op there.
   *
   * **While secureDelete() is on, the WAL is emptied too**
   * (`wal_checkpoint(TRUNCATE)`), even when no page was freed: a deleted
   * or rewritten row's earlier frames stay in the WAL otherwise, whatever
   * `secure_delete` overwrote in the file. A checkpoint that cannot finish
   * now -- a reader in the middle of a read, or a write batch still open
   * on this connection -- is owed, said once, and settled by
   * settleOwedCheckpoint().
   * @param max_msecs 0 for one pass; else the budget for several.
   * @return The pages still on the freelist afterwards, -1 when the connection is closed or a statement failed.
   */
  [[nodiscard]] qint64 reclaimFreedPages( int max_msecs );

  /**
   * @brief One pass of reclaimFreedPages() and nothing else: no checkpoint, whatever secureDelete() says.
   *
   * **Deliberately no checkpoint**: what follows a delete's own pass only
   * moves pages still in use towards the start of the file; the content a
   * delete freed has already left the WAL by that delete's own
   * reclaimFreedPages(). Whoever runs the passes empties the WAL once at
   * their end (emptyWal()).
   * @return The pages still on the freelist afterwards, -1 when the connection is closed or a statement failed.
   */
  [[nodiscard]] qint64 reclaimOnePass();

  /**
   * @brief The pages on the freelist as last read: at open, and after every pass of reclaimFreedPages() or reclaimOnePass(); 0 when closed.
   *
   * A member read, no statement: what the database thread checks after
   * every task to decide whether more passes should follow.
   */
  [[nodiscard]] inline qint64 freePagesLeft() const noexcept { return m_freePagesLeft; }

  /**
   * @brief `wal_checkpoint(TRUNCATE)` now, secureDelete() on or off.
   *
   * Busy (a reader in the middle of a read, a transaction open on this
   * connection) is owed as reclaimFreedPages()'s checkpoint is only while
   * secureDelete() is on; off, nothing promised it, and
   * `journal_size_limit` trims the WAL at its next reset anyway.
   * @return True when the WAL was emptied; false when it was busy or the connection is closed.
   */
  [[nodiscard]] bool emptyWal();

  /** @brief The size of the file's WAL on disk now, 0 when there is none. */
  [[nodiscard]] qint64 walFileSize() const;

  /** @brief `PRAGMA freelist_count` now (one statement, unlike freePagesLeft()); -1 when closed or unreadable. */
  [[nodiscard]] qint64 readFreePages() const;

  /** @brief The log every delete measured on this connection tells (DeleteMeasure); null for none. Owned by the database thread's runner. */
  void setDeleteTaskLog( DeleteTaskLog* log ) noexcept;

  /**
   * @brief Starts measuring a delete task: call before its statement, then DeleteMeasure::finish() in place of reclaimFreedPages( 0 ).
   * @param kind What the task deletes.
   */
  [[nodiscard]] DeleteMeasure beginDelete( DeleteTaskLog::Kind kind );

  /**
   * @brief Turns SQLite's `secure_delete` on or off: on, what a delete or a rewrite frees is overwritten with zeros in the file, and reclaimFreedPages() empties the WAL.
   *
   * **Kept, and applied by open()**: called before open(), the value
   * waits for it; called while open, the PRAGMA runs at once (it is per
   * connection and may change at any time). Turned off, a checkpoint
   * still owed is forgotten: nothing promised it any more.
   */
  void setSecureDelete( bool on );

  /** @brief The value setSecureDelete() last set; false until it is called. */
  [[nodiscard]] inline bool secureDelete() const noexcept { return m_secureDelete; }

  /**
   * @brief Runs the checkpoint a reclaimFreedPages() could not finish, once: a no-op when none is owed.
   *
   * Called at the database thread's quiet points -- after a write
   * batch's commit, at its periodic tick, before a close -- never in a
   * loop: one still busy stays owed for the next of them.
   */
  void settleOwedCheckpoint();

  /** @brief True while a checkpoint reclaimFreedPages() asked for is still to finish. */
  [[nodiscard]] inline bool isCheckpointOwed() const noexcept { return m_checkpointOwed; }

  /**
   * @brief Writes a consistent copy of the whole file to target_path with SQLite's `VACUUM INTO`: what a backup reads while this connection goes on.
   *
   * **One read transaction, so one moment**: the copy holds every commit
   * made before it began and none after, whatever is in the WAL; a write
   * from this connection waits for it, a reader beside it does not. The
   * copy is compact (no free page) and keeps the file's auto-vacuum mode;
   * its values stay as stored, sealed values included. **Never over a
   * file**: an existing target_path is refused, not replaced, and a copy
   * that fails part way is removed. Must run outside a transaction, as
   * every VACUUM.
   * @param target_path The copy's path: a file that does not exist yet, in a folder that does.
   * @return True when the whole copy is written; false when the connection is closed, target_path exists or the statement failed.
   */
  [[nodiscard]] bool snapshotInto( const QString& target_path );

private:
  /** @brief `wal_checkpoint(TRUNCATE)`, then the owed flag from its answer; says once that it is busy. */
  void checkpoint();

  /** @brief `PRAGMA freelist_count`; -1 (said) when it cannot be read. */
  [[nodiscard]] static qint64 readFreePageCount( const QSqlDatabase& db );

  /**
   * @brief One pass: at most c_vacuumPagesPerPass of free_pages given back in one transaction, then the freelist read again into m_freePagesLeft.
   * @return The pages left, -1 when a statement failed.
   */
  [[nodiscard]] qint64 givePagesBackOnce( QSqlDatabase& db, qint64 free_pages );

  QString m_connectionName;
  QString m_databasePath;
  bool m_secureDelete{ false };
  bool m_checkpointOwed{ false };
  qint64 m_freePagesLeft{ 0 };
  DeleteTaskLog* mp_deleteTaskLog{ nullptr };
};

#endif // MM_DATABASECONNECTION_H
