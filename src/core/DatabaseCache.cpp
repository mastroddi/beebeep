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

#include "DatabaseCache.h"
#include "DiskSpace.h"
#include "Log.h"
#include "LogText.h"

#include <QDateTime>
#include <QScopeGuard>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <utility>

namespace
{

/** A content-addressed value's place: its table and its hash -- the row's key, never rewritten. */
DatabaseSealContext hashSealContext( QLatin1StringView table, const QByteArray& content_hash )
{
  DatabaseSealContext context( table, QLatin1StringView( "encrypted_data" ) );
  context.add( content_hash );
  return context;
}

/** An archive's content: its uuid, the row's key. */
DatabaseSealContext archiveSealContext( const QUuid& archive_uuid )
{
  DatabaseSealContext context( QLatin1StringView( "chat_archives" ), QLatin1StringView( "encrypted_content" ) );
  context.add( archive_uuid );
  return context;
}
const QString c_metaTableName = QStringLiteral( "cache_meta" );

/**
 * The most bytes of archive media one delete batch frees: with "Always delete data securely" on, each freed page
 * is zeroed through the WAL, so the WAL holds one batch at most, not the whole archive.
 */
constexpr qint64 c_archiveMediaDeleteBatchBytes = 8 * 1024 * 1024;

/** Same key beebeep.db uses in its own db_meta -- never change it, existing files store their salt under it. */
const QString c_encryptionSaltMetaKey = QStringLiteral( "encryption_salt" );

/** @brief A time as stored: milliseconds since the epoch, 0 for none. */
qint64 storedTime( const QDateTime& time )
{
  return time.isValid() ? time.toMSecsSinceEpoch() : 0;
}

QDateTime timeFromStored( qint64 msecs, bool utc )
{
  if( msecs == 0 )
    return QDateTime();
  return utc ? QDateTime::fromMSecsSinceEpoch( msecs, QTimeZone::UTC ) : QDateTime::fromMSecsSinceEpoch( msecs );
}

/**
 * @brief Deletes every row of a table keyed by content_hash whose hash is not in referenced_hashes -- the start's sweeps.
 *
 * A list of keys compared in memory, never a blob read: linear in the
 * table's rows.
 * @return How many rows were deleted, -1 when a statement failed.
 */
int removeContentRowsExcept( const QSqlDatabase& db, const QString& table_name, const QSet<QByteArray>& referenced_hashes )
{
  QList<QByteArray> orphan_hashes;
  {
    QSqlQuery select_query( db );
    if( !select_query.exec( QStringLiteral( "SELECT content_hash FROM %1;" ).arg( table_name ) ) )
    {
      qCWarning( lcDatabase ) << "DatabaseCache failed to list" << table_name << ":" << select_query.lastError().text();
      return -1;
    }
    while( select_query.next() )
    {
      const QByteArray content_hash = select_query.value( 0 ).toByteArray();
      if( !referenced_hashes.contains( content_hash ) )
        orphan_hashes.append( content_hash );
    }
  }

  QSqlQuery delete_query( db );
  delete_query.prepare( QStringLiteral( "DELETE FROM %1 WHERE content_hash = :content_hash;" ).arg( table_name ) );
  for( const QByteArray& content_hash : std::as_const( orphan_hashes ) )
  {
    delete_query.bindValue( ":content_hash", content_hash );
    if( !delete_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseCache failed to remove an orphan row of" << table_name << ":" << delete_query.lastError().text();
      return -1;
    }
  }
  return static_cast<int>( orphan_hashes.size() );
}
}

DatabaseCache::DatabaseCache()
  : m_connection( QStringLiteral( "MMSQL-Cache" ) )
{
}

DatabaseCache::~DatabaseCache()
{
  DatabaseCache::close();
}

bool DatabaseCache::open( const QString& db_path, const QByteArray& password )
{
  // The same rule as beebeep.db: no password, nothing opened, no file made.
  if( password.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache refusing to open" << LogText::ownPath( db_path ) << "without a password";
    return false;
  }

  // Closed on every refusal, as beebeep.db's open(): nothing writes into a file this open refused.
  auto close_unless_opened = qScopeGuard( [ this ]() { DatabaseCache::close(); } );

  if( !m_connection.open( db_path ) )
    return false;

  if( !initializeSchema() )
    return false;

  QByteArray salt;
  if( !loadOrCreateEncryptionSalt( salt ) )
    return false;

  // No canary/wrong-password detection of its own -- see this class's own
  // comment: beebeep.db's open() already validated this exact password.
  m_cipher.setKey( password, salt );
  close_unless_opened.dismiss();
  return true;
}

void DatabaseCache::close()
{
  m_connection.close();
  m_cipher.clearKey();
}

qint64 DatabaseCache::availableBytesForOwnPath() const
{
  if( !m_connection.isOpen() )
    return -1;

  return DiskSpace::availableBytes( m_connection.databasePath() );
}

bool DatabaseCache::loadOrCreateEncryptionSalt( QByteArray& out_salt )
{
  QByteArray salt;
  switch( m_connection.readMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
  {
  case DatabaseConnection::MetaRead::Found:
    if( !DatabaseCipher::isValidSalt( salt ) )
    {
      qCWarning( lcDatabase ) << "DatabaseCache found a malformed encryption salt in" << c_metaTableName << "(" << salt.size() << "bytes) -- refusing to open";
      return false;
    }
    out_salt = salt;
    return true;

  case DatabaseConnection::MetaRead::NotFound:
    // A brand-new file -- mint the salt and persist it before anything is ever encrypted with it.
    salt = DatabaseCipher::generateSalt();
    if( !m_connection.writeMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
      return false;
    out_salt = salt;
    return true;

  case DatabaseConnection::MetaRead::Error:
    break;
  }

  qCWarning( lcDatabase ) << "DatabaseCache could not read its encryption salt -- refusing to open";
  return false;
}

bool DatabaseCache::initializeSchema()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot initialize schema on closed database";
    return false;
  }

  // WAL/incremental-auto-vacuum pragmas already applied by
  // DatabaseConnection::open() before this is ever called.

  QSqlQuery create_meta_table_query( db );
  if( !create_meta_table_query.exec( "CREATE TABLE IF NOT EXISTS cache_meta (key TEXT PRIMARY KEY, value BLOB NOT NULL);" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to create cache_meta table:" << create_meta_table_query.lastError().text();
    return false;
  }

  QSqlQuery create_vault_table_query( db );
  const QString sql_create_vault_table =
    "CREATE TABLE IF NOT EXISTS voice_message_vault ("
    "  content_hash   BLOB PRIMARY KEY,"
    "  encrypted_data BLOB NOT NULL,"
    "  updated_at     INTEGER NOT NULL,"
    "  kind           INTEGER NOT NULL DEFAULT 0"
    ");";

  if( !create_vault_table_query.exec( sql_create_vault_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to create voice_message_vault table:" << create_vault_table_query.lastError().text();
    return false;
  }

  // **Every kind BeeBEEP makes, despite the table's name** (VaultKind):
  // younger than the table, so a per-column step, 0 (Voice) on every row
  // before it -- what each one was. The name stays: every row is sealed
  // under it (hashSealContext()), and a rename would make each one
  // unreadable.
  bool has_kind_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "voice_message_vault" ), QStringLiteral( "kind" ), has_kind_column ) )
    return false;
  if( !has_kind_column )
  {
    QSqlQuery alter_query( db );
    if( !alter_query.exec( "ALTER TABLE voice_message_vault ADD COLUMN kind INTEGER NOT NULL DEFAULT 0;" ) )
    {
      qCWarning( lcDatabase ) << "DatabaseCache failed to add voice_message_vault.kind:" << alter_query.lastError().text();
      return false;
    }
    qCDebug( lcDatabase ) << "DatabaseCache added voice_message_vault.kind";
  }

  // The pictures' thumbnails, shaped as the vault: created where missing,
  // so an older beecache.db gains the table at its next open.
  QSqlQuery create_thumbnail_table_query( db );
  if( !create_thumbnail_table_query.exec(
        "CREATE TABLE IF NOT EXISTS attachment_thumbnails ("
        "  content_hash   BLOB PRIMARY KEY,"
        "  encrypted_data BLOB NOT NULL,"
        "  updated_at     INTEGER NOT NULL"
        ");" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to create attachment_thumbnails table:" << create_thumbnail_table_query.lastError().text();
    return false;
  }

  // The chat archives: created where missing, so an older
  // beecache.db gains them at its next open. The title and the origin are
  // in clear, like beebeep.db's names, so the list needs no decryption;
  // what an archive shows is encrypted.
  const QStringList archive_tables = {
    QStringLiteral( "CREATE TABLE IF NOT EXISTS chat_archives ("
                    "  archive_uuid      TEXT PRIMARY KEY,"
                    "  title             TEXT NOT NULL,"
                    "  origin_folder     TEXT NOT NULL,"
                    "  imported_at       INTEGER NOT NULL,"
                    "  first_at          INTEGER NOT NULL DEFAULT 0,"
                    "  last_at           INTEGER NOT NULL DEFAULT 0,"
                    "  entry_count       INTEGER NOT NULL,"
                    "  link_kind         INTEGER NOT NULL DEFAULT 0,"
                    "  linked_uuid       TEXT NOT NULL DEFAULT '',"
                    "  encrypted_content BLOB NOT NULL,"
                    "  UNIQUE (origin_folder, title)"
                    ");" ),
    QStringLiteral( "CREATE TABLE IF NOT EXISTS chat_archive_media ("
                    "  content_hash   BLOB PRIMARY KEY,"
                    "  kind           INTEGER NOT NULL,"
                    "  encrypted_data BLOB NOT NULL"
                    ");" ),
    QStringLiteral( "CREATE TABLE IF NOT EXISTS chat_archive_media_refs ("
                    "  archive_uuid TEXT NOT NULL,"
                    "  content_hash BLOB NOT NULL,"
                    "  PRIMARY KEY (archive_uuid, content_hash)"
                    ");" ) };
  for( const QString& sql : archive_tables )
  {
    QSqlQuery create_archive_table_query( db );
    if( !create_archive_table_query.exec( sql ) )
    {
      qCWarning( lcDatabase ) << "DatabaseCache failed to create a chat archive table:" << create_archive_table_query.lastError().text();
      return false;
    }
  }

  return true;
}

bool DatabaseCache::saveVaultEntry( const QByteArray& content_hash, const QByteArray& plaintext_bytes, VaultKind kind )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot save a vault entry on closed database";
    return false;
  }

  // Proactive: better to decline now than discover mid-write that the disk
  // filled up -- same DiskSpace::c_minimumFreeBytes floor every other
  // BeeBEEP write already respects (see this method's own doc comment).
  const qint64 available = availableBytesForOwnPath();
  if( available >= 0 && available < plaintext_bytes.size() + DiskSpace::c_minimumFreeBytes )
  {
    qCWarning( lcDatabase ) << "DatabaseCache declining to vault" << plaintext_bytes.size() << "bytes -- not enough free disk space";
    return false;
  }

  const QByteArray encrypted_data = m_cipher.encrypt( plaintext_bytes, hashSealContext( QLatin1StringView( "voice_message_vault" ), content_hash ) );
  if( encrypted_data.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to encrypt a vault entry";
    return false;
  }

  QSqlQuery query( db );
  query.prepare(
    "INSERT OR IGNORE INTO voice_message_vault (content_hash, encrypted_data, updated_at, kind) "
    "VALUES (:content_hash, :encrypted_data, :updated_at, :kind);"
  );
  query.bindValue( ":content_hash", content_hash );
  query.bindValue( ":encrypted_data", encrypted_data );
  query.bindValue( ":updated_at", QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() );
  query.bindValue( ":kind", static_cast<int>( kind ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to save a vault entry:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseCache::hasVaultEntry( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;

  QSqlQuery query( db );
  query.prepare( "SELECT 1 FROM voice_message_vault WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to look for a vault entry:" << query.lastError().text();
    return false;
  }
  return query.next();
}

QByteArray DatabaseCache::loadVaultEntry( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot load a vault entry on closed database";
    return QByteArray();
  }

  QSqlQuery query( db );
  query.prepare( "SELECT encrypted_data FROM voice_message_vault WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to load a vault entry:" << query.lastError().text();
    return QByteArray();
  }

  if( !query.next() )
    return QByteArray();

  const QByteArray encrypted_data = query.value( 0 ).toByteArray();
  return m_cipher.decrypt( encrypted_data, hashSealContext( QLatin1StringView( "voice_message_vault" ), content_hash ) );
}

bool DatabaseCache::removeVaultEntry( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot remove a vault entry on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM voice_message_vault WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to remove a vault entry:" << query.lastError().text();
    return false;
  }

  return true;
}

int DatabaseCache::removeVaultEntriesExcept( const QSet<QByteArray>& referenced_hashes )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot sweep the vault on closed database";
    return -1;
  }

  return removeContentRowsExcept( db, QStringLiteral( "voice_message_vault" ), referenced_hashes );
}

bool DatabaseCache::saveAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot save an attachment thumbnail on closed database";
    return false;
  }

  const qint64 available = availableBytesForOwnPath();
  if( available >= 0 && available < thumbnail_bytes.size() + DiskSpace::c_minimumFreeBytes )
  {
    qCWarning( lcDatabase ) << "DatabaseCache declining to store an attachment thumbnail -- not enough free disk space";
    return false;
  }

  const QByteArray encrypted_data = m_cipher.encrypt( thumbnail_bytes, hashSealContext( QLatin1StringView( "attachment_thumbnails" ), content_hash ) );
  if( encrypted_data.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to encrypt an attachment thumbnail";
    return false;
  }

  QSqlQuery query( db );
  query.prepare(
    "INSERT OR IGNORE INTO attachment_thumbnails (content_hash, encrypted_data, updated_at) "
    "VALUES (:content_hash, :encrypted_data, :updated_at);"
  );
  query.bindValue( ":content_hash", content_hash );
  query.bindValue( ":encrypted_data", encrypted_data );
  query.bindValue( ":updated_at", QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to save an attachment thumbnail:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseCache::hasAttachmentThumbnail( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;

  QSqlQuery query( db );
  query.prepare( "SELECT 1 FROM attachment_thumbnails WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to look for an attachment thumbnail:" << query.lastError().text();
    return false;
  }
  return query.next();
}

QByteArray DatabaseCache::loadAttachmentThumbnail( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot load an attachment thumbnail on closed database";
    return QByteArray();
  }

  QSqlQuery query( db );
  query.prepare( "SELECT encrypted_data FROM attachment_thumbnails WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to load an attachment thumbnail:" << query.lastError().text();
    return QByteArray();
  }

  if( !query.next() )
    return QByteArray();

  return m_cipher.decrypt( query.value( 0 ).toByteArray(), hashSealContext( QLatin1StringView( "attachment_thumbnails" ), content_hash ) );
}

bool DatabaseCache::removeAttachmentThumbnail( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot remove an attachment thumbnail on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM attachment_thumbnails WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to remove an attachment thumbnail:" << query.lastError().text();
    return false;
  }

  return true;
}

int DatabaseCache::removeAttachmentThumbnailsExcept( const QSet<QByteArray>& referenced_hashes )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot sweep the attachment thumbnails on closed database";
    return -1;
  }

  return removeContentRowsExcept( db, QStringLiteral( "attachment_thumbnails" ), referenced_hashes );
}

void DatabaseCache::setDeleteTaskLog( DeleteTaskLog* log ) noexcept
{
  m_connection.setDeleteTaskLog( log );
}

DeleteMeasure DatabaseCache::beginDelete( DeleteTaskLog::Kind kind )
{
  return m_connection.beginDelete( kind );
}

qint64 DatabaseCache::reclaimFreedPages( int max_msecs )
{
  return m_connection.reclaimFreedPages( max_msecs );
}

qint64 DatabaseCache::reclaimOnePass()
{
  return m_connection.reclaimOnePass();
}

qint64 DatabaseCache::freePagesLeft() const noexcept
{
  return m_connection.freePagesLeft();
}

bool DatabaseCache::emptyWal()
{
  return m_connection.emptyWal();
}

qint64 DatabaseCache::walFileSize() const
{
  return m_connection.walFileSize();
}

void DatabaseCache::setSecureDelete( bool on )
{
  m_connection.setSecureDelete( on );
}

void DatabaseCache::settleOwedCheckpoint()
{
  m_connection.settleOwedCheckpoint();
}

bool DatabaseCache::isOpen() const
{
  return m_connection.isOpen();
}

bool DatabaseCache::snapshotInto( const QString& target_path )
{
  return m_connection.snapshotInto( target_path );
}

QByteArray DatabaseCache::loadPlayableVoice( const QByteArray& content_hash )
{
  const QByteArray vaulted = loadVaultEntry( content_hash );
  return vaulted.isNull() ? loadChatArchiveMedia( content_hash ) : vaulted;
}

QByteArray DatabaseCache::loadChatArchiveMedia( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return QByteArray();

  QSqlQuery query( db );
  query.prepare( "SELECT encrypted_data FROM chat_archive_media WHERE content_hash = :content_hash;" );
  query.bindValue( ":content_hash", content_hash );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to load a chat archive's media:" << query.lastError().text();
    return QByteArray();
  }
  if( !query.next() )
    return QByteArray();
  return m_cipher.decrypt( query.value( 0 ).toByteArray(), hashSealContext( QLatin1StringView( "chat_archive_media" ), content_hash ) );
}

DatabaseCache::ArchiveSaveOutcome DatabaseCache::saveChatArchive( const ChatArchiveImportItem& item )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || !item.archive.isValid() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache cannot save a chat archive: closed database or no id";
    return ArchiveSaveOutcome::Failed;
  }

  QSqlQuery exists_query( db );
  exists_query.prepare( "SELECT 1 FROM chat_archives WHERE origin_folder = :origin_folder AND title = :title;" );
  exists_query.bindValue( ":origin_folder", item.archive.originFolder );
  exists_query.bindValue( ":title", item.archive.title );
  if( !exists_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to look for a chat archive:" << exists_query.lastError().text();
    return ArchiveSaveOutcome::Failed;
  }
  const bool already_here = exists_query.next();
  exists_query.finish(); // a statement left open would make the COMMIT below fail
  if( already_here )
    return ArchiveSaveOutcome::AlreadyHere;

  // The media not stored yet, once each.
  QList<ChatArchiveMedia> new_media;
  QSet<QByteArray> seen_hashes;
  qint64 bytes_to_write = 0;
  for( const ChatArchiveMedia& media : item.media )
  {
    if( media.contentHash.isEmpty() || seen_hashes.contains( media.contentHash ) )
      continue;
    seen_hashes.insert( media.contentHash );
    QSqlQuery media_query( db );
    media_query.prepare( "SELECT 1 FROM chat_archive_media WHERE content_hash = :content_hash;" );
    media_query.bindValue( ":content_hash", media.contentHash );
    if( !media_query.exec() )
      return ArchiveSaveOutcome::Failed;
    const bool stored_already = media_query.next();
    media_query.finish();
    if( stored_already )
      continue;
    new_media.append( media );
    bytes_to_write += media.bytes.size();
  }

  const QByteArray content_bytes = item.content.toByteArray();
  bytes_to_write += content_bytes.size();
  const qint64 available = availableBytesForOwnPath();
  if( available >= 0 && available < bytes_to_write + DiskSpace::c_minimumFreeBytes )
  {
    qCWarning( lcDatabase ) << "DatabaseCache declining to store a chat archive -- not enough free disk space";
    return ArchiveSaveOutcome::Declined;
  }

  const QByteArray encrypted_content = m_cipher.encrypt( content_bytes, archiveSealContext( item.archive.id ) );
  if( encrypted_content.isEmpty() )
    return ArchiveSaveOutcome::Failed;

  if( !db.transaction() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache could not begin a transaction for a chat archive:" << db.lastError().text();
    return ArchiveSaveOutcome::Failed;
  }

  const QString archive_uuid = item.archive.id.toString( QUuid::WithoutBraces );
  bool ok = true;
  QSqlQuery insert_query( db );
  insert_query.prepare(
    "INSERT INTO chat_archives (archive_uuid, title, origin_folder, imported_at, first_at, last_at, entry_count, link_kind, linked_uuid, encrypted_content) "
    "VALUES (:archive_uuid, :title, :origin_folder, :imported_at, :first_at, :last_at, :entry_count, :link_kind, :linked_uuid, :encrypted_content);" );
  insert_query.bindValue( ":archive_uuid", archive_uuid );
  insert_query.bindValue( ":title", item.archive.title.isNull() ? QStringLiteral( "" ) : item.archive.title );
  insert_query.bindValue( ":origin_folder", item.archive.originFolder.isNull() ? QStringLiteral( "" ) : item.archive.originFolder );
  insert_query.bindValue( ":imported_at", storedTime( item.archive.importedAt ) );
  insert_query.bindValue( ":first_at", storedTime( item.archive.firstAt ) );
  insert_query.bindValue( ":last_at", storedTime( item.archive.lastAt ) );
  insert_query.bindValue( ":entry_count", item.archive.entryCount );
  insert_query.bindValue( ":link_kind", static_cast<int>( item.archive.linkKind ) );
  // An empty string, never a null QString: Qt binds that as SQL NULL.
  insert_query.bindValue( ":linked_uuid", item.archive.linkedUuid.isNull() ? QStringLiteral( "" ) : item.archive.linkedUuid.toString( QUuid::WithoutBraces ) );
  insert_query.bindValue( ":encrypted_content", encrypted_content );
  ok = insert_query.exec();
  if( !ok )
    qCWarning( lcDatabase ) << "DatabaseCache failed to insert a chat archive:" << insert_query.lastError().text();

  for( const ChatArchiveMedia& media : new_media )
  {
    if( !ok )
      break;
    const QByteArray encrypted_data = m_cipher.encrypt( media.bytes, hashSealContext( QLatin1StringView( "chat_archive_media" ), media.contentHash ) );
    QSqlQuery media_insert( db );
    media_insert.prepare( "INSERT OR IGNORE INTO chat_archive_media (content_hash, kind, encrypted_data) VALUES (:content_hash, :kind, :encrypted_data);" );
    media_insert.bindValue( ":content_hash", media.contentHash );
    media_insert.bindValue( ":kind", static_cast<int>( media.kind ) );
    media_insert.bindValue( ":encrypted_data", encrypted_data );
    ok = !encrypted_data.isEmpty() && media_insert.exec();
    if( !ok )
      qCWarning( lcDatabase ) << "DatabaseCache failed to insert a chat archive's media:" << media_insert.lastError().text();
  }

  for( const QByteArray& content_hash : std::as_const( seen_hashes ) )
  {
    if( !ok )
      break;
    QSqlQuery ref_insert( db );
    ref_insert.prepare( "INSERT OR IGNORE INTO chat_archive_media_refs (archive_uuid, content_hash) VALUES (:archive_uuid, :content_hash);" );
    ref_insert.bindValue( ":archive_uuid", archive_uuid );
    ref_insert.bindValue( ":content_hash", content_hash );
    ok = ref_insert.exec();
    if( !ok )
      qCWarning( lcDatabase ) << "DatabaseCache failed to reference a chat archive's media:" << ref_insert.lastError().text();
  }

  if( !ok || !db.commit() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to store a chat archive, rolled back:" << db.lastError().text();
    db.rollback();
    return ArchiveSaveOutcome::Failed;
  }
  return ArchiveSaveOutcome::Stored;
}

QList<ChatArchive> DatabaseCache::loadChatArchives()
{
  QList<ChatArchive> archives;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return archives;

  QSqlQuery query( db );
  if( !query.exec( "SELECT archive_uuid, title, origin_folder, imported_at, first_at, last_at, entry_count, link_kind, linked_uuid "
                   "FROM chat_archives ORDER BY last_at DESC, title ASC, archive_uuid ASC;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to list the chat archives:" << query.lastError().text();
    return archives;
  }
  while( query.next() )
  {
    ChatArchive archive;
    archive.id = QUuid::fromString( query.value( 0 ).toString() );
    archive.title = query.value( 1 ).toString();
    archive.originFolder = query.value( 2 ).toString();
    archive.importedAt = timeFromStored( query.value( 3 ).toLongLong(), true );
    archive.firstAt = timeFromStored( query.value( 4 ).toLongLong(), false );
    archive.lastAt = timeFromStored( query.value( 5 ).toLongLong(), false );
    archive.entryCount = query.value( 6 ).toInt();
    // A kind a newer build wrote reads as none.
    const int link_kind = query.value( 7 ).toInt();
    archive.linkKind = link_kind >= 0 && link_kind < static_cast<int>( ChatArchive::LinkKind::NumLinkKinds )
                         ? static_cast<ChatArchive::LinkKind>( link_kind ) : ChatArchive::LinkKind::None;
    archive.linkedUuid = QUuid::fromString( query.value( 8 ).toString() );
    if( archive.isValid() )
      archives.append( archive );
  }
  return archives;
}

int DatabaseCache::relinkUserChatArchives( const QUuid& from_user_uuid, const QUuid& to_user_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || from_user_uuid.isNull() || to_user_uuid.isNull() )
    return -1;

  QSqlQuery query( db );
  query.prepare( "UPDATE chat_archives SET linked_uuid = :to_uuid WHERE link_kind = :link_kind AND linked_uuid = :from_uuid;" );
  query.bindValue( ":to_uuid", to_user_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":link_kind", static_cast<int>( ChatArchive::LinkKind::User ) );
  query.bindValue( ":from_uuid", from_user_uuid.toString( QUuid::WithoutBraces ) );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to move the chat archives of a user:" << query.lastError().text();
    return -1;
  }
  return query.numRowsAffected();
}

ChatArchiveContent DatabaseCache::loadChatArchiveContent( const QUuid& archive_id, bool* ok )
{
  if( ok )
    *ok = false;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return ChatArchiveContent();

  QSqlQuery query( db );
  query.prepare( "SELECT encrypted_content FROM chat_archives WHERE archive_uuid = :archive_uuid;" );
  query.bindValue( ":archive_uuid", archive_id.toString( QUuid::WithoutBraces ) );
  if( !query.exec() || !query.next() )
    return ChatArchiveContent();

  const QByteArray content_bytes = m_cipher.decrypt( query.value( 0 ).toByteArray(), archiveSealContext( archive_id ) );
  if( content_bytes.isNull() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache could not decrypt the chat archive" << qPrintable( archive_id.toString( QUuid::WithoutBraces ) );
    return ChatArchiveContent();
  }
  return ChatArchiveContent::fromByteArray( content_bytes, ok );
}

QHash<QByteArray, QByteArray> DatabaseCache::loadChatArchiveThumbnails( const QUuid& archive_id )
{
  QHash<QByteArray, QByteArray> thumbnails;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return thumbnails;

  QSqlQuery query( db );
  query.prepare( "SELECT media.content_hash, media.encrypted_data FROM chat_archive_media AS media "
                 "JOIN chat_archive_media_refs AS refs ON refs.content_hash = media.content_hash "
                 "WHERE refs.archive_uuid = :archive_uuid AND media.kind = :kind;" );
  query.bindValue( ":archive_uuid", archive_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":kind", static_cast<int>( ChatArchiveMedia::Kind::Thumbnail ) );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to load a chat archive's thumbnails:" << query.lastError().text();
    return thumbnails;
  }
  while( query.next() )
  {
    const QByteArray bytes = m_cipher.decrypt( query.value( 1 ).toByteArray(), hashSealContext( QLatin1StringView( "chat_archive_media" ), query.value( 0 ).toByteArray() ) );
    if( !bytes.isNull() )
      thumbnails.insert( query.value( 0 ).toByteArray(), bytes );
  }
  return thumbnails;
}

bool DatabaseCache::removeChatArchive( const QUuid& archive_id )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;
  if( !db.transaction() )
    return false;

  // The archive leaves the list at once, with its references; its media follow in batches.
  const QString archive_uuid = archive_id.toString( QUuid::WithoutBraces );
  const QStringList statements = {
    QStringLiteral( "DELETE FROM chat_archives WHERE archive_uuid = :archive_uuid;" ),
    QStringLiteral( "DELETE FROM chat_archive_media_refs WHERE archive_uuid = :archive_uuid;" ) };
  bool ok = true;
  for( const QString& statement : statements )
  {
    QSqlQuery query( db );
    query.prepare( statement );
    query.bindValue( ":archive_uuid", archive_uuid );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseCache failed to remove a chat archive:" << query.lastError().text();
      ok = false;
      break;
    }
  }

  if( !ok || !db.commit() )
  {
    db.rollback();
    return false;
  }
  if( m_connection.secureDelete() )
    (void)m_connection.emptyWal();

  removeOrphanedChatArchiveMedia();
  return true;
}

void DatabaseCache::removeOrphanedChatArchiveMedia()
{
  QSqlDatabase db = m_connection.database();
  QSqlQuery select( db );
  if( !select.exec( QStringLiteral( "SELECT content_hash, length(encrypted_data) FROM chat_archive_media "
                                    "WHERE content_hash NOT IN (SELECT content_hash FROM chat_archive_media_refs);" ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseCache failed to find the media no archive shows:" << select.lastError().text();
    return;
  }

  QList<QList<QByteArray>> batches;
  qint64 batch_bytes = 0;
  while( select.next() )
  {
    const qint64 bytes = select.value( 1 ).toLongLong();
    if( batches.isEmpty() || ( batch_bytes > 0 && batch_bytes + bytes > c_archiveMediaDeleteBatchBytes ) )
    {
      batches.append( QList<QByteArray>() );
      batch_bytes = 0;
    }
    batches.last().append( select.value( 0 ).toByteArray() );
    batch_bytes += bytes;
  }
  select.finish();

  for( const QList<QByteArray>& batch : std::as_const( batches ) )
  {
    if( !db.transaction() )
      return;
    QSqlQuery remove( db );
    remove.prepare( QStringLiteral( "DELETE FROM chat_archive_media WHERE content_hash = :content_hash;" ) );
    bool ok = true;
    for( const QByteArray& content_hash : batch )
    {
      remove.bindValue( ":content_hash", content_hash );
      if( !remove.exec() )
      {
        ok = false;
        break;
      }
    }
    if( !ok || !db.commit() )
    {
      // Left for the next archive's delete, which looks for every row no archive shows.
      qCWarning( lcDatabase ) << "DatabaseCache failed to remove a batch of archive media:" << remove.lastError().text();
      db.rollback();
      return;
    }
    archiveMediaBatchRemoved();
    if( m_connection.secureDelete() )
      (void)m_connection.emptyWal();
  }
}

void DatabaseCache::archiveMediaBatchRemoved()
{
}
