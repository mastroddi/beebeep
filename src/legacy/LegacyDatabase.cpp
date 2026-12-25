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

#include "LegacyDatabase.h"
#include "DiskSpace.h"
#include "Log.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QTimeZone>

#include <utility>

namespace
{

/** A 5.x user's payload: bound to its row's uuid, so a payload moved to another row does not open. */
DatabaseSealContext userSealContext( const QUuid& uuid )
{
  DatabaseSealContext context( QLatin1StringView( "legacy_users" ), QLatin1StringView( "payload" ) );
  context.add( uuid );
  return context;
}

/** A 5.x file transfer's payload: bound to its row's key -- message, peer, direction. */
DatabaseSealContext fileTransferSealContext( const QUuid& message_uuid, const QUuid& peer_uuid, int direction )
{
  DatabaseSealContext context( QLatin1StringView( "legacy_file_transfers" ), QLatin1StringView( "payload" ) );
  context.add( message_uuid ).add( peer_uuid ).add( static_cast<qint64>( direction ) );
  return context;
}
const QString c_metaTableName = QStringLiteral( "legacy_meta" );
/** The uuids of the accounts more than one installation uses: a format byte, then 16 bytes each. */
const QString c_sharedAccountsMetaKey = QStringLiteral( "sharedAccounts" );
const QString c_leftToNobodyMetaKey = QStringLiteral( "leftToNobody" );
constexpr char c_uuidListFormat = 1; ///< The first byte of each list of uuids in the meta table.
constexpr qsizetype c_uuidBytes = 16;

/** Same key beebeep.db and beecache.db use in their own meta tables. */
const QString c_encryptionSaltMetaKey = QStringLiteral( "encryption_salt" );

/** A few rows of short strings: a fixed estimate is enough for the free-space floor. */
constexpr qint64 c_estimatedRowBytes = 4096;

const QString c_payloadNicknameKey = QStringLiteral( "nickname" );
const QString c_payloadAccountNameKey = QStringLiteral( "accountName" );
const QString c_payloadDomainNameKey = QStringLiteral( "domainName" );
const QString c_payloadNewGenerationKey = QStringLiteral( "newGeneration" );
const QString c_payloadLastSeenAtKey = QStringLiteral( "lastSeenAt" );
const QString c_payloadListedOnlyKey = QStringLiteral( "listedOnly" );
const QString c_payloadBoundHashKey = QStringLiteral( "boundHash" );
const QString c_payloadEarlierHashesKey = QStringLiteral( "earlierHashes" );
const QString c_payloadHostNameKey = QStringLiteral( "hostName" );

// legacy_file_transfers payload keys
const QString c_transferFileNameKey = QStringLiteral( "fileName" );
const QString c_transferHostPortKey = QStringLiteral( "hostPort" );
const QString c_transferSizeKey = QStringLiteral( "size" );
const QString c_transferIdKey = QStringLiteral( "id" );
const QString c_transferPasswordKey = QStringLiteral( "password" );
const QString c_transferFileHashKey = QStringLiteral( "fileHash" );
const QString c_transferChatPrivateIdKey = QStringLiteral( "chatPrivateId" );
const QString c_transferLastModifiedKey = QStringLiteral( "lastModified" );
const QString c_transferMimeTypeKey = QStringLiteral( "mimeType" );
const QString c_transferContentTypeKey = QStringLiteral( "contentType" );
const QString c_transferDurationMsKey = QStringLiteral( "durationMs" );
const QString c_transferContentSha256Key = QStringLiteral( "contentSha256" );
const QString c_transferVaultContentHashKey = QStringLiteral( "vaultContentHash" );
const QString c_transferVaultSizeKey = QStringLiteral( "vaultSize" );
const QString c_transferPeerHostKey = QStringLiteral( "peerHost" );
const QString c_transferLocalPathKey = QStringLiteral( "localPath" );
const QString c_transferUpdatedAtKey = QStringLiteral( "updatedAt" );
}

LegacyDatabase::LegacyDatabase()
  : m_connection( QStringLiteral( "MMSQL-Legacy" ) )
{
}

LegacyDatabase::~LegacyDatabase()
{
  LegacyDatabase::close();
}

bool LegacyDatabase::open( const QString& db_path, const QByteArray& password )
{
  if( !m_connection.open( db_path ) )
    return false;

  // **Deliberately NORMAL here and FULL in the other two files**: each commit
  // of this file runs on the network thread, which every socket waits on, and
  // a HELLO is two of them -- in WAL mode FULL is an fsync apiece. NORMAL
  // survives an application crash whole and loses only the last commits on a
  // power cut, which this file can afford: everything in it is relearned from
  // the next HELLO.
  QSqlQuery synchronous_query( m_connection.database() );
  if( !synchronous_query.exec( QStringLiteral( "PRAGMA synchronous=NORMAL;" ) ) )
    qCWarning( lcDatabase ) << "LegacyDatabase failed to set synchronous=NORMAL:" << synchronous_query.lastError().text();

  QByteArray salt;
  if( !initializeSchema() || !loadOrCreateEncryptionSalt( salt ) )
  {
    close();
    return false;
  }

  m_cipher.setKey( password, salt );
  return true;
}

void LegacyDatabase::close()
{
  m_connection.close();
  m_cipher.clearKey();
}

bool LegacyDatabase::isOpen() const
{
  return m_connection.isOpen() && m_cipher.hasKey();
}

bool LegacyDatabase::snapshotInto( const QString& target_path )
{
  if( !isOpen() )
    return false;
  return m_connection.snapshotInto( target_path );
}

int LegacyDatabase::synchronousLevel() const
{
  if( !m_connection.isOpen() )
    return -1;

  // A pragma is per connection: only this file's own connection reads what open() set.
  QSqlQuery query( m_connection.database() );
  if( !query.exec( QStringLiteral( "PRAGMA synchronous;" ) ) || !query.next() )
    return -1;

  return query.value( 0 ).toInt();
}

qint64 LegacyDatabase::availableBytesForOwnPath() const
{
  if( !m_connection.isOpen() )
    return -1;

  return DiskSpace::availableBytes( m_connection.databasePath() );
}

bool LegacyDatabase::hasRoomToWrite() const
{
  const qint64 available = availableBytesForOwnPath();
  if( available >= 0 && available < c_estimatedRowBytes + DiskSpace::c_minimumFreeBytes )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase declining to write -- not enough free disk space";
    return false;
  }
  return true;
}

bool LegacyDatabase::loadOrCreateEncryptionSalt( QByteArray& out_salt )
{
  QByteArray salt;
  switch( m_connection.readMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
  {
  case DatabaseConnection::MetaRead::Found:
    if( !DatabaseCipher::isValidSalt( salt ) )
    {
      qCWarning( lcDatabase ) << "LegacyDatabase found a malformed encryption salt in" << c_metaTableName << "(" << salt.size() << "bytes) -- refusing to open";
      return false;
    }
    out_salt = salt;
    return true;

  case DatabaseConnection::MetaRead::NotFound:
    salt = DatabaseCipher::generateSalt();
    if( !m_connection.writeMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
      return false;
    out_salt = salt;
    return true;

  case DatabaseConnection::MetaRead::Error:
    break;
  }

  qCWarning( lcDatabase ) << "LegacyDatabase could not read its encryption salt -- refusing to open";
  return false;
}

bool LegacyDatabase::initializeSchema()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot initialize schema on closed database";
    return false;
  }

  static const char* const c_schemaStatements[] = {
    "CREATE TABLE IF NOT EXISTS legacy_meta (key TEXT PRIMARY KEY, value BLOB NOT NULL);",
    "CREATE TABLE IF NOT EXISTS legacy_users ("
    "  uuid      TEXT PRIMARY KEY,"
    "  user_hash TEXT NOT NULL,"
    "  payload   BLOB NOT NULL"
    ");",
    "CREATE INDEX IF NOT EXISTS legacy_users_user_hash ON legacy_users (user_hash);",
    "CREATE TABLE IF NOT EXISTS legacy_groups ("
    "  uuid       TEXT PRIMARY KEY,"
    "  private_id TEXT NOT NULL UNIQUE,"
    "  has_left   INTEGER NOT NULL DEFAULT 0"
    ");",
    "CREATE TABLE IF NOT EXISTS legacy_addresses ("
    "  user_uuid         TEXT NOT NULL,"
    "  host_address      TEXT NOT NULL,"
    "  host_port         INTEGER NOT NULL,"
    "  last_connected_at INTEGER NOT NULL,"
    "  PRIMARY KEY (user_uuid, host_address, host_port)"
    ");",
    "CREATE TABLE IF NOT EXISTS legacy_file_transfers ("
    "  message_id TEXT NOT NULL,"
    "  peer_uuid  TEXT NOT NULL,"
    "  direction  INTEGER NOT NULL,"
    "  payload    BLOB NOT NULL,"
    "  PRIMARY KEY (message_id, peer_uuid, direction)"
    ");"
  };

  for( const char* statement : c_schemaStatements )
  {
    QSqlQuery query( db );
    if( !query.exec( QString::fromLatin1( statement ) ) )
    {
      qCWarning( lcDatabase ) << "LegacyDatabase failed to initialize its schema:" << query.lastError().text();
      return false;
    }
  }

  return true;
}

QList<LegacyUserRecord> LegacyDatabase::loadUsers( QSet<QUuid>* earlier_rows )
{
  QList<LegacyUserRecord> records;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot load users on closed database";
    return records;
  }

  QSqlQuery query( db );
  // In the order they were first written: the oldest of the users only listed by others is the first to go.
  if( !query.exec( "SELECT uuid, user_hash, payload FROM legacy_users ORDER BY rowid;" ) )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to load users:" << query.lastError().text();
    return records;
  }

  QStringList unreadable_uuids;
  while( query.next() )
  {
    const QString stored_uuid = query.value( 0 ).toString();
    const QJsonDocument payload = QJsonDocument::fromJson( m_cipher.decrypt( query.value( 2 ).toByteArray(), userSealContext( QUuid::fromString( stored_uuid ) ) ) );
    LegacyUserRecord record;
    record.uuid = QUuid::fromString( stored_uuid );
    if( record.uuid.isNull() || !payload.isObject() )
    {
      unreadable_uuids.append( stored_uuid );
      continue;
    }

    const QJsonObject object = payload.object();
    record.userHash = query.value( 1 ).toString();
    record.nickname = object.value( c_payloadNicknameKey ).toString();
    record.accountName = object.value( c_payloadAccountNameKey ).toString();
    record.domainName = object.value( c_payloadDomainNameKey ).toString();
    record.isNewGeneration = object.value( c_payloadNewGenerationKey ).toBool();
    const qint64 last_seen_msecs = object.value( c_payloadLastSeenAtKey ).toInteger();
    if( last_seen_msecs > 0 )
      record.lastSeenAt = QDateTime::fromMSecsSinceEpoch( last_seen_msecs, QTimeZone::UTC );
    record.isListedOnly = object.value( c_payloadListedOnlyKey ).toBool();
    record.boundHash = object.value( c_payloadBoundHashKey ).toString();
    for( const QJsonValue& hash : object.value( c_payloadEarlierHashesKey ).toArray() )
      record.earlierHashes.append( hash.toString() );
    record.hostName = object.value( c_payloadHostNameKey ).toString();
    if( earlier_rows && !object.contains( c_payloadBoundHashKey ) )
      earlier_rows->insert( record.uuid );
    records.append( record );
  }
  query.finish();

  if( !unreadable_uuids.isEmpty() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase deleting" << unreadable_uuids.size() << "user row(s) that no longer decrypt -- they are relearned from the old peers";
    for( const QString& stored_uuid : std::as_const( unreadable_uuids ) )
    {
      QSqlQuery delete_query( db );
      delete_query.prepare( "DELETE FROM legacy_users WHERE uuid = :uuid;" );
      delete_query.bindValue( ":uuid", stored_uuid );
      if( !delete_query.exec() )
        qCWarning( lcDatabase ) << "LegacyDatabase failed to delete an unreadable user row:" << delete_query.lastError().text();
    }
  }

  return records;
}

bool LegacyDatabase::saveUsers( const QList<LegacyUserRecord>& records, const QList<QUuid>& removed, const LegacyDatabase::UuidLists& lists )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot save users: database closed";
    return false;
  }
  if( records.isEmpty() && removed.isEmpty() && !lists.sharedAccounts && !lists.leftToNobody )
    return true;
  if( !db.transaction() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot begin the users' transaction:" << db.lastError().text();
    return false;
  }
  bool ok = true;
  for( const LegacyUserRecord& record : records )
  {
    if( !saveUser( record ) )
    {
      ok = false;
      break;
    }
  }
  for( const QUuid& user_uuid : removed )
  {
    if( !ok )
      break;
    QSqlQuery delete_query( db );
    delete_query.prepare( "DELETE FROM legacy_users WHERE uuid = :uuid;" );
    delete_query.bindValue( ":uuid", user_uuid.toString( QUuid::WithoutBraces ) );
    if( !delete_query.exec() )
    {
      qCWarning( lcDatabase ) << "LegacyDatabase failed to delete user" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) ) << "Error:" << delete_query.lastError().text();
      ok = false;
    }
  }
  if( ok && lists.sharedAccounts )
    ok = saveUuidList( c_sharedAccountsMetaKey, *lists.sharedAccounts );
  if( ok && lists.leftToNobody )
    ok = saveUuidList( c_leftToNobodyMetaKey, *lists.leftToNobody );
  if( ok && db.commit() )
    return true;
  qCWarning( lcDatabase ) << "LegacyDatabase rolls back" << records.size() << "user(s) and" << removed.size() << "removal(s)";
  db.rollback();
  return false;
}

bool LegacyDatabase::saveUser( const LegacyUserRecord& record )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || record.uuid.isNull() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot save a user: database closed or null uuid";
    return false;
  }

  if( !hasRoomToWrite() )
    return false;

  QJsonObject object;
  object.insert( c_payloadNicknameKey, record.nickname );
  object.insert( c_payloadAccountNameKey, record.accountName );
  object.insert( c_payloadDomainNameKey, record.domainName );
  object.insert( c_payloadNewGenerationKey, record.isNewGeneration );
  object.insert( c_payloadLastSeenAtKey, record.lastSeenAt.isValid() ? record.lastSeenAt.toMSecsSinceEpoch() : 0 );
  object.insert( c_payloadListedOnlyKey, record.isListedOnly );
  object.insert( c_payloadBoundHashKey, record.boundHash );
  if( !record.earlierHashes.isEmpty() )
    object.insert( c_payloadEarlierHashesKey, QJsonArray::fromStringList( record.earlierHashes ) );
  object.insert( c_payloadHostNameKey, record.hostName );

  const QByteArray payload = m_cipher.encrypt( QJsonDocument( object ).toJson( QJsonDocument::Compact ), userSealContext( record.uuid ) );
  if( payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to encrypt a user payload";
    return false;
  }

  QSqlQuery query( db );
  // **An upsert, never INSERT OR REPLACE**: REPLACE deletes the row, so a column a later build added would lose its value.
  query.prepare( "INSERT INTO legacy_users (uuid, user_hash, payload) VALUES (:uuid, :user_hash, :payload) "
                 "ON CONFLICT(uuid) DO UPDATE SET user_hash = excluded.user_hash, payload = excluded.payload;" );
  query.bindValue( ":uuid", record.uuid.toString( QUuid::WithoutBraces ) );
  // A null QString binds as SQL NULL; a native peer known only by its uuid has no hash yet.
  query.bindValue( ":user_hash", record.userHash.isNull() ? QStringLiteral( "" ) : record.userHash );
  query.bindValue( ":payload", payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to save user" << qPrintable( record.uuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

std::optional<QSet<QUuid>> LegacyDatabase::loadSharedAccounts()
{
  return loadUuidList( c_sharedAccountsMetaKey );
}

std::optional<QSet<QUuid>> LegacyDatabase::loadLeftToNobody()
{
  return loadUuidList( c_leftToNobodyMetaKey );
}

std::optional<QSet<QUuid>> LegacyDatabase::loadUuidList( const QString& key )
{
  QByteArray value;
  switch( m_connection.readMetaValue( c_metaTableName, key, value ) )
  {
  case DatabaseConnection::MetaRead::Found:
    break;
  case DatabaseConnection::MetaRead::NotFound:
    return QSet<QUuid>();
  case DatabaseConnection::MetaRead::Error:
    qCWarning( lcDatabase ) << "LegacyDatabase could not read" << qPrintable( key );
    return std::nullopt;
  }
  if( value.isEmpty() || value.at( 0 ) != c_uuidListFormat || ( value.size() - 1 ) % c_uuidBytes != 0 )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot read" << qPrintable( key ) << "in the form it is written in:" << value.size() << "byte(s)";
    return std::nullopt;
  }

  QSet<QUuid> uuids;
  for( qsizetype i = 1; i < value.size(); i += c_uuidBytes ) // past the format's byte
    uuids.insert( QUuid::fromRfc4122( QByteArrayView( value ).sliced( i, c_uuidBytes ) ) );
  return uuids;
}

bool LegacyDatabase::saveUuidList( const QString& key, const QSet<QUuid>& uuids )
{
  if( !isOpen() || !hasRoomToWrite() )
    return false;

  QByteArray value( 1, c_uuidListFormat );
  for( const QUuid& uuid : uuids )
    value.append( uuid.toRfc4122() );
  return m_connection.writeMetaValue( c_metaTableName, key, value );
}

QList<LegacyGroupRecord> LegacyDatabase::loadGroups()
{
  QList<LegacyGroupRecord> records;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot load groups on closed database";
    return records;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT uuid, private_id, has_left FROM legacy_groups;" ) )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to load groups:" << query.lastError().text();
    return records;
  }

  while( query.next() )
  {
    LegacyGroupRecord record;
    record.uuid = QUuid::fromString( query.value( 0 ).toString() );
    record.privateId = query.value( 1 ).toString();
    record.hasLeft = query.value( 2 ).toInt() != 0;
    if( record.uuid.isNull() || record.privateId.isEmpty() )
      continue;
    records.append( record );
  }

  return records;
}

bool LegacyDatabase::saveGroup( const LegacyGroupRecord& record )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || record.uuid.isNull() || record.privateId.isEmpty() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot save a group: database closed, null uuid or empty private id";
    return false;
  }

  if( !hasRoomToWrite() )
    return false;

  // Two keys, the uuid and the UNIQUE private id: what REPLACE did to another row holding the same private id, done first.
  QSqlQuery clear_query( db );
  clear_query.prepare( "DELETE FROM legacy_groups WHERE private_id = :private_id AND uuid <> :uuid;" );
  clear_query.bindValue( ":private_id", record.privateId );
  clear_query.bindValue( ":uuid", record.uuid.toString( QUuid::WithoutBraces ) );
  if( !clear_query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to clear another group of the same private id:" << clear_query.lastError().text();
    return false;
  }

  // An upsert, as saveUser()'s.
  QSqlQuery query( db );
  query.prepare( "INSERT INTO legacy_groups (uuid, private_id, has_left) VALUES (:uuid, :private_id, :has_left) "
                 "ON CONFLICT(uuid) DO UPDATE SET private_id = excluded.private_id, has_left = excluded.has_left;" );
  query.bindValue( ":uuid", record.uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":private_id", record.privateId );
  query.bindValue( ":has_left", record.hasLeft ? 1 : 0 );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to save group" << qPrintable( record.uuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

QList<KnownAddress> LegacyDatabase::loadAddresses()
{
  QList<KnownAddress> addresses;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot load addresses on closed database";
    return addresses;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT user_uuid, host_address, host_port, last_connected_at FROM legacy_addresses;" ) )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to load addresses:" << query.lastError().text();
    return addresses;
  }

  while( query.next() )
  {
    KnownAddress address;
    address.userUuid = QUuid::fromString( query.value( 0 ).toString() );
    address.networkAddress = NetworkAddress( QHostAddress( query.value( 1 ).toString() ), static_cast<quint16>( query.value( 2 ).toUInt() ) );
    const qint64 last_connected_msecs = query.value( 3 ).toLongLong();
    if( last_connected_msecs > 0 )
      address.lastConnectedAt = QDateTime::fromMSecsSinceEpoch( last_connected_msecs, QTimeZone::UTC );
    if( address.userUuid.isNull() || !address.networkAddress.isHostAddressValid() || !address.networkAddress.isHostPortValid() )
      continue;
    addresses.append( address );
  }

  return addresses;
}

bool LegacyDatabase::saveAddress( const KnownAddress& address )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || address.userUuid.isNull() || !address.networkAddress.isHostAddressValid() || !address.networkAddress.isHostPortValid() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot save an address: database closed, null uuid or address not dialable";
    return false;
  }

  if( !hasRoomToWrite() )
    return false;

  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO legacy_addresses (user_uuid, host_address, host_port, last_connected_at) "
    "VALUES (:user_uuid, :host_address, :host_port, :last_connected_at) "
    "ON CONFLICT(user_uuid, host_address, host_port) DO UPDATE SET last_connected_at = excluded.last_connected_at;" // an upsert, as saveUser()'s
  );
  query.bindValue( ":user_uuid", address.userUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":host_address", address.networkAddress.hostAddress().toString() );
  query.bindValue( ":host_port", address.networkAddress.hostPort() );
  query.bindValue( ":last_connected_at", address.lastConnectedAt.isValid() ? address.lastConnectedAt.toMSecsSinceEpoch() : 0 );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to save address" << qPrintable( address.networkAddress.toString() )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool LegacyDatabase::removeAddress( const NetworkAddress& network_address )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot remove an address on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM legacy_addresses WHERE host_address = :host_address AND host_port = :host_port;" );
  query.bindValue( ":host_address", network_address.hostAddress().toString() );
  query.bindValue( ":host_port", network_address.hostPort() );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to remove address" << qPrintable( network_address.toString() )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

QList<LegacyFileTransferRecord> LegacyDatabase::loadFileTransfers()
{
  QList<LegacyFileTransferRecord> records;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot load file transfers on closed database";
    return records;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT message_id, peer_uuid, direction, payload FROM legacy_file_transfers;" ) )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to load file transfers:" << query.lastError().text();
    return records;
  }

  QList<LegacyFileTransferRecord> unreadable;
  while( query.next() )
  {
    LegacyFileTransferRecord record;
    record.messageId = QUuid::fromString( query.value( 0 ).toString() );
    record.peerUuid = QUuid::fromString( query.value( 1 ).toString() );
    const int direction = query.value( 2 ).toInt();
    record.direction = direction == static_cast<int>( FileTransferRecord::Direction::Receive ) ? FileTransferRecord::Direction::Receive : FileTransferRecord::Direction::Send;
    const QJsonDocument payload = QJsonDocument::fromJson( m_cipher.decrypt( query.value( 3 ).toByteArray(),
                                                                             fileTransferSealContext( record.messageId, record.peerUuid, direction ) ) );
    if( record.messageId.isNull() || record.peerUuid.isNull() || !payload.isObject() )
    {
      unreadable.append( record );
      continue;
    }

    const QJsonObject object = payload.object();
    record.info.fileName = object.value( c_transferFileNameKey ).toString();
    record.info.hostPort = static_cast<quint16>( object.value( c_transferHostPortKey ).toInt() );
    record.info.size = object.value( c_transferSizeKey ).toInteger();
    record.info.id = static_cast<quint64>( object.value( c_transferIdKey ).toInteger() );
    record.info.password = object.value( c_transferPasswordKey ).toString().toUtf8();
    record.info.fileHash = object.value( c_transferFileHashKey ).toString();
    record.info.chatPrivateId = object.value( c_transferChatPrivateIdKey ).toString();
    const qint64 last_modified_msecs = object.value( c_transferLastModifiedKey ).toInteger();
    if( last_modified_msecs > 0 )
      record.info.lastModified = QDateTime::fromMSecsSinceEpoch( last_modified_msecs, QTimeZone::UTC );
    record.info.mimeType = object.value( c_transferMimeTypeKey ).toString();
    const int content_type = object.value( c_transferContentTypeKey ).toInt();
    if( content_type >= 0 && content_type < static_cast<int>( LegacyFileInfo::ContentType::NumContentTypes ) )
      record.info.contentType = static_cast<LegacyFileInfo::ContentType>( content_type );
    record.info.durationMs = object.value( c_transferDurationMsKey ).toInteger( -1 );
    record.info.contentSha256 = QByteArray::fromBase64( object.value( c_transferContentSha256Key ).toString().toLatin1() );
    record.vaultContentHash = QByteArray::fromBase64( object.value( c_transferVaultContentHashKey ).toString().toLatin1() );
    record.vaultSize = object.value( c_transferVaultSizeKey ).toInteger();
    record.peerHost = QHostAddress( object.value( c_transferPeerHostKey ).toString() );
    record.localPath = object.value( c_transferLocalPathKey ).toString();
    const qint64 updated_at_msecs = object.value( c_transferUpdatedAtKey ).toInteger();
    if( updated_at_msecs > 0 )
      record.updatedAt = QDateTime::fromMSecsSinceEpoch( updated_at_msecs, QTimeZone::UTC );
    records.append( record );
  }

  for( const LegacyFileTransferRecord& dead : unreadable )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase drops the unreadable file transfer row of message" << qPrintable( dead.messageId.toString( QUuid::WithoutBraces ) );
    (void)removeFileTransfer( dead.messageId, dead.peerUuid, dead.direction );
  }

  return records;
}

bool LegacyDatabase::saveFileTransfer( const LegacyFileTransferRecord& record )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || !record.isValid() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot save a file transfer: database closed or invalid record";
    return false;
  }

  if( !hasRoomToWrite() )
    return false;

  QJsonObject object;
  object.insert( c_transferFileNameKey, record.info.fileName );
  object.insert( c_transferHostPortKey, static_cast<int>( record.info.hostPort ) );
  object.insert( c_transferSizeKey, record.info.size );
  object.insert( c_transferIdKey, static_cast<qint64>( record.info.id ) );
  object.insert( c_transferPasswordKey, QString::fromUtf8( record.info.password ) );
  object.insert( c_transferFileHashKey, record.info.fileHash );
  object.insert( c_transferChatPrivateIdKey, record.info.chatPrivateId );
  object.insert( c_transferLastModifiedKey, record.info.lastModified.isValid() ? record.info.lastModified.toMSecsSinceEpoch() : 0 );
  object.insert( c_transferMimeTypeKey, record.info.mimeType );
  object.insert( c_transferContentTypeKey, static_cast<int>( record.info.contentType ) );
  object.insert( c_transferDurationMsKey, record.info.durationMs );
  object.insert( c_transferContentSha256Key, QString::fromLatin1( record.info.contentSha256.toBase64() ) );
  if( record.isConvertedVoice() )
  {
    object.insert( c_transferVaultContentHashKey, QString::fromLatin1( record.vaultContentHash.toBase64() ) );
    object.insert( c_transferVaultSizeKey, record.vaultSize );
  }
  object.insert( c_transferPeerHostKey, record.peerHost.isNull() ? QString() : record.peerHost.toString() );
  object.insert( c_transferLocalPathKey, record.localPath );
  object.insert( c_transferUpdatedAtKey, record.updatedAt.isValid() ? record.updatedAt.toMSecsSinceEpoch() : QDateTime::currentMSecsSinceEpoch() );

  const QByteArray payload = m_cipher.encrypt( QJsonDocument( object ).toJson( QJsonDocument::Compact ),
                                               fileTransferSealContext( record.messageId, record.peerUuid, static_cast<int>( record.direction ) ) );
  if( payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to encrypt a file transfer payload";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO legacy_file_transfers (message_id, peer_uuid, direction, payload) VALUES (:message_id, :peer_uuid, :direction, :payload) "
                 "ON CONFLICT(message_id, peer_uuid, direction) DO UPDATE SET payload = excluded.payload;" ); // an upsert, as saveUser()'s
  query.bindValue( ":message_id", record.messageId.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", record.peerUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( record.direction ) );
  query.bindValue( ":payload", payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to save the file transfer of message" << qPrintable( record.messageId.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool LegacyDatabase::removeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase cannot remove a file transfer on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM legacy_file_transfers WHERE message_id = :message_id AND peer_uuid = :peer_uuid AND direction = :direction;" );
  query.bindValue( ":message_id", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "LegacyDatabase failed to remove the file transfer of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}
