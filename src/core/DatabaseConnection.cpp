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

#include "DatabaseConnection.h"
#include "Log.h"
#include "LogText.h"
#include "PrivateFolder.h"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>
#include <mutex>

namespace
{
/** Pages given back per pass of reclaimFreedPages(): one megabyte at SQLite's 4 KB page, a bounded pause of the database thread. */
constexpr int c_vacuumPagesPerPass = 256;

/**
 * The size SQLite trims the WAL (or a kept rollback journal) back to after a
 * checkpoint resets it: 4 MiB, about SQLite's own automatic checkpoint at
 * 1,000 pages. Without it a WAL keeps the size of its biggest burst -- the
 * 88,000-message clear left 37-48 MB behind.
 */
constexpr qint64 c_journalSizeLimitBytes = 4LL * 1024 * 1024;

/** `PRAGMA auto_vacuum`'s value for INCREMENTAL, as SQLite reads it back. */
constexpr int c_autoVacuumIncremental = 2;

/** @brief Runs one statement of open()'s and says when it fails; open() goes on either way, as for its other PRAGMAs. */
void exec( const QSqlDatabase& db, const QString& statement )
{
  QSqlQuery query( db );
  if( !query.exec( statement ) )
    qCWarning( lcDatabase ) << "DatabaseConnection failed to run" << statement << ":" << query.lastError().text();
}
}

DatabaseConnection::DatabaseConnection( const QString& connection_name_prefix )
  : m_connectionName( QStringLiteral( "%1-%2" ).arg( connection_name_prefix, QUuid::createUuid().toString( QUuid::WithoutBraces ) ) )
{
}

DatabaseConnection::~DatabaseConnection()
{
  close();
}

DatabaseConnection::Journal DatabaseConnection::journalFor( const QString& db_path )
{
  if( db_path.isEmpty() || db_path == QLatin1String( ":memory:" ) )
    return Journal::WriteAhead;
  const QString folder = QFileInfo( db_path ).absolutePath();
  if( !PrivateFolder::isOnRemoteVolume( folder ) )
    return Journal::WriteAhead;

  static std::once_flag said;
  std::call_once( said, [ &folder ]()
  {
    const bool unc = folder.startsWith( QLatin1String( "//" ) ) || folder.startsWith( QLatin1String( "\\\\" ) );
    qCWarning( lcDatabase ) << "DatabaseConnection: the databases in" << LogText::ownPath( folder ) << "are on" << ( unc ? "a network share (UNC path)" : "a mapped network drive" )
                            << "-- rollback journal, never WAL: SQLite cannot share WAL's memory over a network";
  } );
  return Journal::Rollback;
}

bool DatabaseConnection::open( const QString& db_path )
{
  return open( db_path, journalFor( db_path ) );
}

bool DatabaseConnection::open( const QString& db_path, Journal journal )
{
  if( isOpen() )
    return true;

  QSqlDatabase db = QSqlDatabase::addDatabase( QStringLiteral( "QSQLITE" ), m_connectionName );
  db.setDatabaseName( db_path );

  if( !db.open() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection failed to open database at path:" << LogText::ownPath( db_path )
                             << "Error:" << db.lastError().text();
    return false;
  }

  m_databasePath = db_path;
  qCDebug( lcDatabase ) << "DatabaseConnection successfully opened database file at:" << LogText::ownPath( db_path );

  // **Deliberately before anything reads the schema, on every connection**: a database may come from outside (a
  // backup restored), and with trusted_schema off no function or virtual table its schema names runs with our
  // code's trust. Ours names none, so nothing loses anything.
  exec( db, QStringLiteral( "PRAGMA trusted_schema=OFF;" ) );

  // **Rollback: the exclusive lock before anything reads the file**: a file
  // already in WAL is then read through private memory, never the `-shm`
  // a network volume cannot map; DELETE folds its WAL in, and NORMAL plus a
  // read hand the lock back for the search's connection.
  const bool rollback = journal == Journal::Rollback;
  if( rollback )
    exec( db, QStringLiteral( "PRAGMA locking_mode=EXCLUSIVE;" ) );

  // **auto_vacuum strictly before journal_mode**: it only takes effect on a
  // file with no page written yet, and switching a fresh file to WAL already
  // writes its header -- set in the other order, SQLite silently ignores it.
  // Matters most for beecache.db, whose rows are large blobs meant to be
  // deleted again later; harmless on beebeep.db.
  // **Read first, set only when it differs**: setting it, even to the value
  // the file already has, rewrites the file's first page -- an open would
  // then never leave a file as it was, not even one a newer build wrote.
  QSqlQuery auto_vacuum_query( db );
  const bool incremental_already = auto_vacuum_query.exec( QStringLiteral( "PRAGMA auto_vacuum;" ) ) && auto_vacuum_query.next()
                                   && auto_vacuum_query.value( 0 ).toInt() == c_autoVacuumIncremental;
  auto_vacuum_query.finish();
  if( !incremental_already && !auto_vacuum_query.exec( QStringLiteral( "PRAGMA auto_vacuum=INCREMENTAL;" ) ) )
    qCWarning( lcDatabase ) << "DatabaseConnection failed to set incremental auto-vacuum:" << auto_vacuum_query.lastError().text();

  QSqlQuery journal_query( db );
  if( !journal_query.exec( rollback ? QStringLiteral( "PRAGMA journal_mode=DELETE;" ) : QStringLiteral( "PRAGMA journal_mode=WAL;" ) ) )
    qCWarning( lcDatabase ) << "DatabaseConnection failed to set the journal mode:" << journal_query.lastError().text();

  if( rollback )
  {
    exec( db, QStringLiteral( "PRAGMA locking_mode=NORMAL;" ) );
    exec( db, QStringLiteral( "SELECT count(*) FROM sqlite_master;" ) );
  }

  exec( db, QStringLiteral( "PRAGMA journal_size_limit=%1;" ).arg( c_journalSizeLimitBytes ) );
  exec( db, m_secureDelete ? QStringLiteral( "PRAGMA secure_delete=ON;" ) : QStringLiteral( "PRAGMA secure_delete=OFF;" ) );
  m_freePagesLeft = readFreePageCount( db ); // a session that ended before its pages were given back left them here

  // Off by default in SQLite, and per connection: a child row declared
  // `ON DELETE CASCADE` goes with its parent only while this is on.
  QSqlQuery foreign_keys_query( db );
  if( !foreign_keys_query.exec( QStringLiteral( "PRAGMA foreign_keys=ON;" ) ) )
    qCWarning( lcDatabase ) << "DatabaseConnection failed to turn foreign keys on:" << foreign_keys_query.lastError().text();

  return true;
}

bool DatabaseConnection::openForReading( const QString& db_path )
{
  if( isOpen() )
    return true;

  QSqlDatabase db = QSqlDatabase::addDatabase( QStringLiteral( "QSQLITE" ), m_connectionName );
  db.setDatabaseName( db_path );
  db.setConnectOptions( QStringLiteral( "QSQLITE_OPEN_READONLY" ) );

  if( !db.open() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection failed to open database for reading at path:" << LogText::ownPath( db_path )
                             << "Error:" << db.lastError().text();
    return false;
  }

  m_databasePath = db_path;
  qCDebug( lcDatabase ) << "DatabaseConnection opened database file for reading at:" << LogText::ownPath( db_path );
  exec( db, QStringLiteral( "PRAGMA trusted_schema=OFF;" ) ); // as open() does: before anything reads the schema
  return true;
}

void DatabaseConnection::close()
{
  if( !QSqlDatabase::contains( m_connectionName ) )
    return;

  {
    QSqlDatabase db = QSqlDatabase::database( m_connectionName, false );
    if( db.isOpen() )
      db.close();
  }
  QSqlDatabase::removeDatabase( m_connectionName );
  m_databasePath.clear();
  m_checkpointOwed = false; // the last connection's close checkpoints by itself; a later open owes nothing
  m_freePagesLeft = 0;
  qCDebug( lcDatabase ) << "DatabaseConnection closed connection:" << m_connectionName;
}

bool DatabaseConnection::isOpen() const
{
  return QSqlDatabase::contains( m_connectionName ) && QSqlDatabase::database( m_connectionName, false ).isOpen();
}

QSqlDatabase DatabaseConnection::database() const
{
  if( !QSqlDatabase::contains( m_connectionName ) )
    return QSqlDatabase();

  return QSqlDatabase::database( m_connectionName, false );
}

QString DatabaseConnection::databasePath() const
{
  return m_databasePath;
}

qint64 DatabaseConnection::reclaimFreedPages( int max_msecs )
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
    return -1;

  const qint64 before = readFreePageCount( db );
  m_freePagesLeft = std::max<qint64>( before, 0 );
  if( before <= 0 )
  {
    if( before == 0 && m_secureDelete )
      checkpoint(); // a row that freed no whole page still left its frames in the WAL
    return before;
  }

  QElapsedTimer elapsed;
  elapsed.start();
  qint64 left = before;
  do
  {
    left = givePagesBackOnce( db, left );
    if( left < 0 )
      return -1;
  }
  while( left > 0 && max_msecs > 0 && elapsed.elapsed() < max_msecs );

  qCDebug( lcDatabase ) << "DatabaseConnection gave back" << ( before - left ) << "freed page(s) of" << LogText::ownPath( m_databasePath ) << "in" << elapsed.elapsed() << "ms," << left << "left";
  if( m_secureDelete )
    checkpoint();
  return left;
}

qint64 DatabaseConnection::reclaimOnePass()
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
    return -1;

  const qint64 before = readFreePageCount( db );
  if( before <= 0 )
  {
    m_freePagesLeft = std::max<qint64>( before, 0 );
    return before;
  }
  return givePagesBackOnce( db, before );
}

bool DatabaseConnection::emptyWal()
{
  checkpoint();
  const bool emptied = !m_checkpointOwed;
  if( !m_secureDelete )
    m_checkpointOwed = false; // nothing promised it: journal_size_limit trims the WAL at its next reset anyway
  return emptied;
}

qint64 DatabaseConnection::walFileSize() const
{
  return m_databasePath.isEmpty() ? 0 : QFileInfo( m_databasePath + QStringLiteral( "-wal" ) ).size();
}

qint64 DatabaseConnection::readFreePages() const
{
  const QSqlDatabase db = database();
  return db.isOpen() ? readFreePageCount( db ) : -1;
}

void DatabaseConnection::setDeleteTaskLog( DeleteTaskLog* log ) noexcept
{
  mp_deleteTaskLog = log;
}

DeleteMeasure DatabaseConnection::beginDelete( DeleteTaskLog::Kind kind )
{
  return DeleteMeasure( this, mp_deleteTaskLog, kind );
}

qint64 DatabaseConnection::readFreePageCount( const QSqlDatabase& db )
{
  QSqlQuery query( db );
  if( !query.exec( QStringLiteral( "PRAGMA freelist_count;" ) ) || !query.next() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection could not read its freelist:" << query.lastError().text();
    return -1;
  }
  return query.value( 0 ).toLongLong();
}

qint64 DatabaseConnection::givePagesBackOnce( QSqlDatabase& db, qint64 free_pages )
{
  // **One page per statement, one transaction per pass**: `PRAGMA
  // incremental_vacuum(N)` frees a page per row stepped, and Qt's SQLite
  // driver steps a statement with no result column exactly once, whatever
  // N says -- so a pass is c_vacuumPagesPerPass statements of one page
  // each. Left to autocommit each would fsync on its own (a second and a
  // half per pass); inside one transaction a pass costs milliseconds. A
  // transaction already open (a write batch) takes the pages with it.
  const bool own_transaction = db.transaction();
  for( int page = 0; page < c_vacuumPagesPerPass && page < free_pages; ++page )
  {
    QSqlQuery vacuum_query( db );
    if( !vacuum_query.exec( QStringLiteral( "PRAGMA incremental_vacuum(1);" ) ) )
    {
      qCWarning( lcDatabase ) << "DatabaseConnection could not give freed pages back:" << vacuum_query.lastError().text();
      if( own_transaction )
        db.rollback();
      return -1;
    }
  }
  if( own_transaction && !db.commit() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection could not commit the pages given back:" << db.lastError().text();
    return -1;
  }
  const qint64 left = readFreePageCount( db );
  m_freePagesLeft = std::max<qint64>( left, 0 );
  return left;
}

void DatabaseConnection::setSecureDelete( bool on )
{
  m_secureDelete = on;
  if( !on )
    m_checkpointOwed = false;

  QSqlDatabase db = database();
  if( !db.isOpen() )
    return; // open() applies it

  exec( db, on ? QStringLiteral( "PRAGMA secure_delete=ON;" ) : QStringLiteral( "PRAGMA secure_delete=OFF;" ) );
  qCDebug( lcDatabase ) << "DatabaseConnection secure delete" << ( on ? "on" : "off" ) << "for" << LogText::ownPath( m_databasePath );
}

void DatabaseConnection::settleOwedCheckpoint()
{
  if( m_checkpointOwed && m_secureDelete )
    checkpoint();
}

void DatabaseConnection::checkpoint()
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
    return;

  // **Busy is an answer, not a failure**: the first column says a reader or
  // a writer kept the WAL from being emptied. Inside this connection's own
  // open transaction SQLite refuses the statement ("table is locked"):
  // owed the same way, settled after the commit.
  QSqlQuery query( db );
  const bool ran = query.exec( QStringLiteral( "PRAGMA wal_checkpoint(TRUNCATE);" ) ) && query.next();
  const bool busy = !ran || query.value( 0 ).toInt() != 0;
  if( busy && !m_checkpointOwed )
    qCDebug( lcDatabase ) << "DatabaseConnection could not empty the WAL of" << LogText::ownPath( m_databasePath ) << "now -- owed:"
                          << ( ran ? QStringLiteral( "a reader or writer is busy" ) : query.lastError().text() );
  m_checkpointOwed = busy;
}

bool DatabaseConnection::readHasColumn( QSqlDatabase& db, const QString& table, const QString& column, bool& out_has_column )
{
  QSqlQuery table_info_query( db );
  if( !table_info_query.exec( QStringLiteral( "PRAGMA table_info(%1);" ).arg( table ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection failed to read the columns of" << table << ":" << table_info_query.lastError().text();
    return false;
  }

  out_has_column = false;
  while( table_info_query.next() )
  {
    if( table_info_query.value( 1 ).toString() == column )
      out_has_column = true;
  }
  return true;
}

DatabaseConnection::MetaRead DatabaseConnection::readMetaValue( const QString& table, const QString& key, QByteArray& out_value ) const
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
    return MetaRead::Error;

  QSqlQuery query( db );
  query.prepare( QStringLiteral( "SELECT value FROM %1 WHERE key = :key;" ).arg( table ) );
  query.bindValue( QStringLiteral( ":key" ), key );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection failed to read" << key << "from" << table << ":" << query.lastError().text();
    return MetaRead::Error;
  }

  if( !query.next() )
    return MetaRead::NotFound;

  out_value = query.value( 0 ).toByteArray();
  return MetaRead::Found;
}

bool DatabaseConnection::writeMetaValue( const QString& table, const QString& key, const QByteArray& value )
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
    return false;

  QSqlQuery query( db );
  // An upsert: a column a later build added to the table keeps its value.
  query.prepare( QStringLiteral( "INSERT INTO %1 (key, value) VALUES (:key, :value) ON CONFLICT(key) DO UPDATE SET value = excluded.value;" ).arg( table ) );
  query.bindValue( QStringLiteral( ":key" ), key );
  query.bindValue( QStringLiteral( ":value" ), value );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection failed to write" << key << "into" << table << ":" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseConnection::snapshotInto( const QString& target_path )
{
  QSqlDatabase db = database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection cannot copy a closed database";
    return false;
  }

  if( target_path.isEmpty() || QFileInfo::exists( target_path ) )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection refuses to copy" << LogText::ownPath( m_databasePath ) << "over" << LogText::ownPath( target_path ) << ": the target exists or is empty";
    return false;
  }

  QSqlQuery query( db );
  if( !query.prepare( QStringLiteral( "VACUUM INTO ?;" ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection could not prepare the copy:" << query.lastError().text();
    return false;
  }
  query.addBindValue( target_path );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseConnection could not copy" << LogText::ownPath( m_databasePath ) << "into" << LogText::ownPath( target_path ) << ":" << query.lastError().text();
    QFile::remove( target_path );
    return false;
  }

  qCDebug( lcDatabase ) << "DatabaseConnection copied" << LogText::ownPath( m_databasePath ) << "into" << LogText::ownPath( target_path );
  return true;
}
