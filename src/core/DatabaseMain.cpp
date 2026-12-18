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

#include "DatabaseMain.h"
#include "DatabaseSavepoint.h"
#include "DiskSpace.h"
#include "Log.h"
#include "LogText.h"
#include <QCryptographicHash>
#include <QFileInfo>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTimeZone>
#include <QVariant>
#include <QUuid>

#include <algorithm>
#include <utility>
#include <functional>
#include <numeric>

namespace
{

/** This database's own key/value metadata table. */
const QString c_metaTableName = QStringLiteral( "db_meta" );

/** Key under which this database's own encryption salt is stored in db_meta -- never change it, existing files store their salt under it. */
const QString c_encryptionSaltMetaKey = QStringLiteral( "encryption_salt" );

/** Key under which the password-verification canary (see resolvePassword()) is stored in db_meta. */
const QString c_canaryMetaKey = QStringLiteral( "encryption_canary" );

/**
 * @brief Before an upsert on `id`: removes another row holding the same uuid, as INSERT OR REPLACE did through the UNIQUE uuid.
 *
 * **Why not INSERT OR REPLACE**: REPLACE deletes the row and inserts a new
 * one, so a column a later build added falls back to its default at every
 * save by this one. The upsert keeps it; this keeps REPLACE's other effect.
 */
bool deleteOtherRowWithUuid( QSqlDatabase& db, QLatin1StringView table, VNumber id, const QUuid& uuid )
{
  QSqlQuery query( db );
  query.prepare( QStringLiteral( "DELETE FROM %1 WHERE uuid = :uuid AND id <> :id;" ).arg( table ) );
  query.bindValue( ":uuid", uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":id", static_cast<qulonglong>( id ) );
  if( query.exec() )
    return true;
  qCWarning( lcDatabase ) << "DatabaseMain failed to clear another row of the same uuid in" << table << ":" << query.lastError().text();
  return false;
}

/** Key of the oldest reader allowed to open this file, in db_meta: a decimal integer (checkMinimumReader()). */
const QString c_minimumReaderMetaKey = QStringLiteral( "min_reader_version" );

/**
 * The reader this build is, against a file's c_minimumReaderMetaKey.
 *
 * **Raised only by a later build whose file a 6.0 must not open**: a sealed
 * value, a table or a meaning an older reader would misread or destroy.
 * Anything that only grows (a column, a JSON key, a table) leaves it alone.
 */
constexpr int c_readerVersion = 1;

// **Each sealed value is bound to its place** (DatabaseSealContext): the
// table, the column, and the fields of its own row nothing rewrites in
// place -- or rewrites only together with the value, sealing it again.

/** A users or groups row's payload: its own id and uuid -- a message names its sender and chat by that id, so two rows' ids swapped fail both. */
DatabaseSealContext idAndUuidSealContext( QLatin1StringView table, VNumber id, const QUuid& uuid )
{
  DatabaseSealContext context( table, QLatin1StringView( "payload" ) );
  context.add( static_cast<qint64>( id ) ).add( uuid );
  return context;
}

/** A payload whose row has one uuid key. */
DatabaseSealContext uuidSealContext( QLatin1StringView table, const QUuid& uuid )
{
  DatabaseSealContext context( table, QLatin1StringView( "payload" ) );
  context.add( uuid );
  return context;
}

/** A file transfer's names and paths: the row's key -- its message, peer and direction. */
DatabaseSealContext fileTransferSealContext( const QUuid& message_uuid, const QUuid& peer_uuid, int direction )
{
  DatabaseSealContext context( QLatin1StringView( "file_transfers" ), QLatin1StringView( "payload" ) );
  context.add( message_uuid ).add( peer_uuid ).add( static_cast<qint64>( direction ) );
  return context;
}

/** A plugin outbox entry's payload: its session, recipient and sequence, the row's key. */
DatabaseSealContext pluginOutboxSealContext( const QUuid& session_uuid, const QUuid& recipient_uuid, qint64 sequence )
{
  DatabaseSealContext context( QLatin1StringView( "plugin_outbox" ), QLatin1StringView( "payload" ) );
  context.add( session_uuid ).add( recipient_uuid ).add( sequence );
  return context;
}

/**
 * A payload whose row has no uuid -- chat_drafts (keyed by the chat's
 * local id) and preset_messages (keyed by a local id): bound to its table
 * and column only. **Deliberately**: a swap between two drafts or two
 * presets stays possible to whoever can write the file; both are low value.
 */
DatabaseSealContext tableSealContext( QLatin1StringView table )
{
  return DatabaseSealContext( table, QLatin1StringView( "payload" ) );
}

/** Below this, saveChatMessage()/saveUser()/saveGroup() defer instead of writing. */
constexpr qint64 c_dbWriteMinimumFreeBytes = 128LL * 1024 * 1024;

/** Must climb back above this (not merely above c_dbWriteMinimumFreeBytes) to leave degraded mode -- hysteresis, avoids flapping right at one boundary. */
constexpr qint64 c_dbWriteRecoveryFreeBytes = 160LL * 1024 * 1024;

/** FIFO cap on m_pendingChatMessages -- bounds memory growth if the disk stays full for a long time under real chat traffic. */
constexpr int c_maxPendingChatMessages = 500;

/** FIFO cap on m_heldOperations, the changes to stored messages held with them: past it the oldest is dropped (a state lost on disk, never a message). */
constexpr int c_maxHeldOperations = 5000;

/** The savepoint savePresetMessageOrder() takes: every position or none. */
const QString c_presetMessageOrderSavepointName = QStringLiteral( "beebeep_preset_order" );

/**
 * @brief Adds known_addresses.host_name to a database written before it existed.
 *
 * The same idempotent per-column step as the file_transfers ones below.
 * An existing row keeps the empty default: reached by its address, what
 * every row written before this column honestly was.
 * @return False if the columns could not be read or the statement failed.
 */
bool addKnownAddressesHostNameColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "known_addresses" ), QStringLiteral( "host_name" ), has_column ) )
    return false;
  if( has_column )
    return true;

  QSqlQuery alter_query( db );
  if( !alter_query.exec( "ALTER TABLE known_addresses ADD COLUMN host_name TEXT NOT NULL DEFAULT '';" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to add known_addresses.host_name:" << alter_query.lastError().text();
    return false;
  }

  qCDebug( lcDatabase ) << "DatabaseMain added known_addresses.host_name";
  return true;
}

/**
 * @brief Adds known_addresses.origin to a database written before it existed.
 *
 * The same idempotent per-column step as host_name above. **A row that
 * carries a name becomes Origin::ByHand**: until this column a name was
 * the only trace of a row the person typed, and a typed name must not
 * start expiring; a `tcp` line's name kept that way by mistake costs one
 * row, and the file names it again at each start anyway.
 * @return False if the columns could not be read or a statement failed.
 */
bool addKnownAddressesOriginColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "known_addresses" ), QStringLiteral( "origin" ), has_column ) )
    return false;
  if( has_column )
    return true;

  QSqlQuery alter_query( db );
  if( !alter_query.exec( "ALTER TABLE known_addresses ADD COLUMN origin INTEGER NOT NULL DEFAULT 0;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to add known_addresses.origin:" << alter_query.lastError().text();
    return false;
  }

  QSqlQuery update_query( db );
  update_query.prepare( "UPDATE known_addresses SET origin = :by_hand WHERE host_name <> '';" );
  update_query.bindValue( ":by_hand", static_cast<int>( KnownAddress::Origin::ByHand ) );
  if( !update_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to mark the named known addresses as typed by hand:" << update_query.lastError().text();
    return false;
  }

  qCDebug( lcDatabase ) << "DatabaseMain added known_addresses.origin," << update_query.numRowsAffected() << "named row(s) marked typed by hand";
  return true;
}

/**
 * @brief Reads known_addresses rows, all of them or one peer's.
 * @param db The open database.
 * @param user_uuid The peer whose rows to read; null for every row.
 * @param ok Set to false when the query failed.
 * @return The rows read.
 */
QList<KnownAddress> readKnownAddresses( QSqlDatabase& db, const QUuid& user_uuid, bool* ok )
{
  QList<KnownAddress> result_list;
  QSqlQuery query( db );
  QString sql = QStringLiteral( "SELECT user_uuid, host_address, host_port, last_connected_at, host_name, origin FROM known_addresses" );
  if( !user_uuid.isNull() )
    sql += QStringLiteral( " WHERE user_uuid = :user_uuid" );
  query.prepare( sql + QLatin1Char( ';' ) );
  if( !user_uuid.isNull() )
    query.bindValue( ":user_uuid", user_uuid.toString( QUuid::WithoutBraces ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load known addresses:" << query.lastError().text();
    *ok = false;
    return result_list;
  }

  while( query.next() )
  {
    KnownAddress known_address;
    known_address.userUuid = QUuid( query.value( 0 ).toString() );
    known_address.networkAddress = NetworkAddress( QHostAddress( query.value( 1 ).toString() ), static_cast<quint16>( query.value( 2 ).toUInt() ) );

    const qint64 last_connected_at_msecs = query.value( 3 ).toLongLong();
    if( last_connected_at_msecs != 0 )
      known_address.lastConnectedAt = QDateTime::fromMSecsSinceEpoch( last_connected_at_msecs );
    known_address.hostName = query.value( 4 ).toString();

    const int origin = query.value( 5 ).toInt();
    known_address.origin = origin > 0 && origin < static_cast<int>( KnownAddress::Origin::NumOrigins )
                         ? static_cast<KnownAddress::Origin>( origin ) : KnownAddress::Origin::Learned;

    result_list.append( known_address );
  }

  *ok = true;
  return result_list;
}

/**
 * @brief Carries out a KnownAddressRetention verdict: deletes its removed rows and writes back its changed ones.
 * @return The number of rows deleted; -1 when a statement failed (what ran before it stays done).
 */
int applyKnownAddressVerdict( QSqlDatabase& db, const KnownAddressRetention::Verdict& verdict )
{
  for( const KnownAddress& row : verdict.changed )
  {
    QSqlQuery query( db );
    query.prepare( "UPDATE known_addresses SET host_name = :host_name, origin = :origin "
                   "WHERE user_uuid = :user_uuid AND host_address = :host_address AND host_port = :host_port;" );
    query.bindValue( ":host_name", row.hostName.isNull() ? QStringLiteral( "" ) : row.hostName );
    query.bindValue( ":origin", static_cast<int>( row.origin ) );
    query.bindValue( ":user_uuid", row.userUuid.toString( QUuid::WithoutBraces ) );
    query.bindValue( ":host_address", row.networkAddress.hostAddress().toString() );
    query.bindValue( ":host_port", row.networkAddress.hostPort() );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to update a known address:" << query.lastError().text();
      return -1;
    }
  }

  for( const KnownAddress& row : verdict.removed )
  {
    QSqlQuery query( db );
    query.prepare( "DELETE FROM known_addresses WHERE user_uuid = :user_uuid AND host_address = :host_address AND host_port = :host_port;" );
    query.bindValue( ":user_uuid", row.userUuid.toString( QUuid::WithoutBraces ) );
    query.bindValue( ":host_address", row.networkAddress.hostAddress().toString() );
    query.bindValue( ":host_port", row.networkAddress.hostPort() );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to delete a known address:" << query.lastError().text();
      return -1;
    }
  }

  return static_cast<int>( verdict.removed.size() );
}

/** Key of the messages family's schema version in db_meta (written with the tables, never changed for an existing file but by a step of a later version). */
const QString c_schemaVersionMetaKey = QStringLiteral( "schema_version" );

/**
 * The shape of the messages family this build writes: 1 is the first,
 * 6.0.0's -- the message's state in columns and child rows, timestamps in
 * milliseconds, no braces around any uuid.
 *
 * **What the number means**: the shape of the family when it was created
 * -- its tables, the names and meanings of their columns, its indexes. A
 * column added to that shape without changing it (the mentions flag, the
 * reaction's chat) is a per-column step (readHasColumn() then ALTER TABLE)
 * and bumps nothing: an older file gains the column at its next open, a
 * newer file is opened as it is, fields only grow. Only a change of a
 * column's name or meaning bumps it, and a lower version is then
 * converted step by step, never dropped (no release before 6.0.0 has
 * messages to convert: nothing is ever dropped).
 */
constexpr int c_messagesSchemaVersion = 1;

/** The savepoint every multi-statement write of a message takes. */
const QString c_messageSavepointName = QStringLiteral( "beebeep_message" );
const QString c_retentionSavepointName = QStringLiteral( "beebeep_retention" );

/** The savepoint of a user's or a group's save: the other row holding its uuid removed, and its own written, together. */
const QString c_ownerRowSavepointName = QStringLiteral( "beebeep_owner_row" );

/** The savepoint the creation of the messages family takes. */
const QString c_messageSchemaSavepointName = QStringLiteral( "beebeep_message_schema" );

/** At most this many values bound to one statement (SQLite's own limit is 32766): a longer list is read in several statements. */
constexpr int c_maxBoundValuesPerStatement = 500;

/**
 * Every chat that has a message, one index seek per chat: the smallest
 * group_id, then the smallest above it, and so on -- never a scan of the
 * table. A WITH clause, followed by the statement that reads `chats`.
 */
const QString c_chatsSkipScan = QStringLiteral(
  "WITH RECURSIVE chats(group_id) AS ("
  "  SELECT MIN(group_id) FROM messages"
  "  UNION ALL"
  "  SELECT ( SELECT MIN(group_id) FROM messages WHERE group_id > chats.group_id ) FROM chats WHERE chats.group_id IS NOT NULL"
  ")" );

/** Every chat that has a reaction, the same way, over the reactions' chat index. */
const QString c_reactedChatsSkipScan = QStringLiteral(
  "WITH RECURSIVE chats(group_id) AS ("
  "  SELECT MIN(group_id) FROM message_reactions"
  "  UNION ALL"
  "  SELECT ( SELECT MIN(group_id) FROM message_reactions WHERE group_id > chats.group_id ) FROM chats WHERE chats.group_id IS NOT NULL"
  ")" );

/** The columns of every whole-message read, in the order DatabaseMain::readChatMessages() reads them. */
QString messageColumns()
{
  return QStringLiteral( "id, message_uuid, group_id, sender_id, timestamp, delivered_at, read_at, starred, voice_played, payload, mentions_me, edited_at, deleted_at, change_shown_at, call_length_ms" );
}

/**
 * @brief A received message not read yet -- the WHERE of the unread rows' partial index.
 *
 * **The local user's id written into the text, never bound**: SQLite uses
 * a partial index only when the query's own terms imply the index's, and
 * it cannot know what a bound parameter will hold. The index and every
 * query that must use it take this same text.
 */
QString unreadCondition()
{
  return QStringLiteral( "sender_id <> %1 AND read_at = 0" ).arg( ID_LOCAL_USER );
}

/** @brief `?,?,...` for count values bound by position. */
QString placeholders( qsizetype count )
{
  QStringList marks;
  marks.reserve( count );
  for( qsizetype i = 0; i < count; ++i )
    marks.append( QStringLiteral( "?" ) );
  return marks.join( QLatin1Char( ',' ) );
}

/**
 * @brief Whether an own message's copy for one recipient is still waited for -- the `waiting` flag its row carries.
 *
 * Pending and Sent wait for the delivery, Delivered for the read --
 * except in the room of whoever is online now, which sends no read
 * receipt: there a copy stops at its delivery. Read and Failed wait for
 * nothing.
 */
bool isReceiptWaiting( ReceiptState state, VNumber group_id ) noexcept
{
  switch( state )
  {
  case ReceiptState::Pending:
  case ReceiptState::Sent:
    return true;
  case ReceiptState::Delivered:
    return group_id != ID_DEFAULT_CHAT;
  default:
    return false;
  }
}

/**
 * @brief The milliseconds a received message's delivery or read is stored as: never 0, which reads back as "not yet".
 * @param receipt_time The receipt's own time.
 * @param message_time The message's time, used when the receipt has none.
 */
qint64 receiptMsecs( const QDateTime& receipt_time, const QDateTime& message_time )
{
  if( receipt_time.isValid() )
    return std::max<qint64>( receipt_time.toMSecsSinceEpoch(), 1 );
  if( message_time.isValid() )
    return std::max<qint64>( message_time.toMSecsSinceEpoch(), 1 );
  return 1;
}

/**
 * @brief Adds messages.mentions_me to a database written before it existed.
 *
 * The same idempotent per-column step as the known_addresses ones above.
 * An existing row keeps the default 0: no message stored before mentions
 * existed called anyone.
 * @return False if the columns could not be read or the statement failed.
 */
bool addMessagesMentionsMeColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "messages" ), QStringLiteral( "mentions_me" ), has_column ) )
    return false;
  if( has_column )
    return true;

  QSqlQuery alter_query( db );
  if( !alter_query.exec( "ALTER TABLE messages ADD COLUMN mentions_me INTEGER NOT NULL DEFAULT 0;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to add messages.mentions_me:" << alter_query.lastError().text();
    return false;
  }

  qCDebug( lcDatabase ) << "DatabaseMain added messages.mentions_me";
  return true;
}

/**
 * @brief Adds messages.edited_at and messages.deleted_at to a database written before they existed.
 *
 * The same idempotent per-column step as messages.mentions_me above. An
 * existing row keeps the default 0: never edited, not deleted.
 * @return False if the columns could not be read or a statement failed.
 */
bool addMessagesChangeColumns( QSqlDatabase& db )
{
  for( const QString& column : { QStringLiteral( "edited_at" ), QStringLiteral( "deleted_at" ), QStringLiteral( "change_shown_at" ) } )
  {
    bool has_column = false;
    if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "messages" ), column, has_column ) )
      return false;
    if( has_column )
      continue;

    QSqlQuery alter_query( db );
    if( !alter_query.exec( QStringLiteral( "ALTER TABLE messages ADD COLUMN %1 INTEGER NOT NULL DEFAULT 0;" ).arg( column ) ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to add messages." << qPrintable( column ) << ":" << alter_query.lastError().text();
      return false;
    }
    qCDebug( lcDatabase ) << "DatabaseMain added messages." << qPrintable( column );
  }
  return true;
}

/**
 * @brief Adds messages.written_here to a database written before it existed, and the partial index of those rows.
 *
 * The same idempotent per-column step as messages.mentions_me above. An
 * existing row keeps the default 0: every row stored before it was a
 * message that really came from its sender. **The index here, not in
 * messageSchemaStatements()**: on an older file those run before the
 * column exists.
 * @return False if the columns could not be read or a statement failed.
 */
bool addMessagesWrittenHereColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "messages" ), QStringLiteral( "written_here" ), has_column ) )
    return false;
  if( !has_column )
  {
    QSqlQuery alter_query( db );
    if( !alter_query.exec( "ALTER TABLE messages ADD COLUMN written_here INTEGER NOT NULL DEFAULT 0;" ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to add messages.written_here:" << alter_query.lastError().text();
      return false;
    }
    qCDebug( lcDatabase ) << "DatabaseMain added messages.written_here";
  }

  QSqlQuery index_query( db );
  if( !index_query.exec( "CREATE INDEX IF NOT EXISTS idx_messages_written_here ON messages(message_uuid) WHERE written_here = 1;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to index messages.written_here:" << index_query.lastError().text();
    return false;
  }
  return true;
}

/**
 * @brief Adds messages.call_length_ms to a database written before it existed.
 *
 * The same idempotent per-column step as messages.written_here above, but
 * **nullable**: NULL is "no call started here", every existing row's.
 * @return False if the columns could not be read or the statement failed.
 */
bool addMessagesCallLengthColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "messages" ), QStringLiteral( "call_length_ms" ), has_column ) )
    return false;
  if( has_column )
    return true;

  QSqlQuery alter_query( db );
  if( !alter_query.exec( "ALTER TABLE messages ADD COLUMN call_length_ms INTEGER;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to add messages.call_length_ms:" << alter_query.lastError().text();
    return false;
  }
  qCDebug( lcDatabase ) << "DatabaseMain added messages.call_length_ms";
  return true;
}

/** The tables of what the local user still owes a message's recipients: its reaction (or the removal), its edit, deletion or poll closing, its vote on a poll. */
const QStringList c_owedActTables{ QStringLiteral( "message_reaction_outbox" ), QStringLiteral( "message_change_outbox" ), QStringLiteral( "message_vote_outbox" ) };

/**
 * @brief Adds queued_active_day to the owed-act tables of a database written before it existed.
 *
 * The same idempotent per-column step as messages.mentions_me above. An
 * existing row keeps the default 0, which the first sweep stamps with
 * today (DatabaseMain::expireOwedActs()): nothing owed at the upgrade is
 * given up before its term, counted from then.
 * @return False if the columns could not be read or a statement failed.
 */
bool addOwedActsQueuedDayColumns( QSqlDatabase& db )
{
  for( const QString& table : c_owedActTables )
  {
    bool has_column = false;
    if( !DatabaseConnection::readHasColumn( db, table, QStringLiteral( "queued_active_day" ), has_column ) )
      return false;
    if( has_column )
      continue;

    QSqlQuery alter_query( db );
    if( !alter_query.exec( QStringLiteral( "ALTER TABLE %1 ADD COLUMN queued_active_day INTEGER NOT NULL DEFAULT 0;" ).arg( table ) ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to add" << qPrintable( table ) << ".queued_active_day:" << alter_query.lastError().text();
      return false;
    }
    qCDebug( lcDatabase ) << "DatabaseMain added" << qPrintable( table ) << ".queued_active_day";
  }
  return true;
}

/**
 * @brief Writes one message's rows of an owed-act table as the whole set owed now: a recipient left out loses its row.
 *
 * **A row kept keeps its day** (queued_active_day), as a message's copy
 * keeps its waiting day: a set that only shrank -- a recipient reached, a
 * recipient pruned -- must not start the wait again. A new act starts it:
 * starts_waiting gives every row the day, and in the reaction outbox a
 * row turning from the reaction to its removal (or back) is a new act too.
 * A row new to the table always takes the day.
 * @param table "message_reaction_outbox", "message_change_outbox" or "message_vote_outbox".
 * @param message_id The message's row id.
 * @param removal_by_recipient Who is owed it; for the reaction outbox whether what is owed is the removal (ignored for the other two).
 * @param active_day The day a row starts waiting on (0: stamped by the next sweep).
 * @param starts_waiting True when the set is a new act's.
 * @return False on a failed statement.
 */
bool writeOwedActRows( QSqlDatabase& db, const QString& table, VNumber message_id, const QHash<VNumber, bool>& removal_by_recipient, int active_day, bool starts_waiting )
{
  const bool is_reaction_table = table == QLatin1String( "message_reaction_outbox" );

  QStringList kept_ids;
  for( auto it = removal_by_recipient.cbegin(); it != removal_by_recipient.cend(); ++it )
    kept_ids.append( QString::number( it.key() ) );
  QSqlQuery delete_query( db );
  delete_query.prepare( kept_ids.isEmpty()
    ? QStringLiteral( "DELETE FROM %1 WHERE message_id = :message_id;" ).arg( table )
    : QStringLiteral( "DELETE FROM %1 WHERE message_id = :message_id AND recipient_id NOT IN (%2);" ).arg( table, kept_ids.join( QLatin1Char( ',' ) ) ) );
  delete_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
  if( !delete_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to clear" << qPrintable( table ) << "of message id" << message_id << ":" << delete_query.lastError().text();
    return false;
  }
  if( removal_by_recipient.isEmpty() )
    return true;

  const QString restart = starts_waiting ? QStringLiteral( "1" )
                          : is_reaction_table ? QStringLiteral( "excluded.is_removal <> %1.is_removal" ).arg( table ) : QStringLiteral( "0" );
  QSqlQuery upsert_query( db );
  upsert_query.prepare( is_reaction_table
    ? QStringLiteral( "INSERT INTO %1 (message_id, recipient_id, is_removal, queued_active_day) VALUES (:message_id, :recipient_id, :is_removal, :day) "
                      "ON CONFLICT(message_id, recipient_id) DO UPDATE SET "
                      "  queued_active_day = CASE WHEN %2 THEN excluded.queued_active_day ELSE %1.queued_active_day END, "
                      "  is_removal = excluded.is_removal;" ).arg( table, restart )
    : QStringLiteral( "INSERT INTO %1 (message_id, recipient_id, queued_active_day) VALUES (:message_id, :recipient_id, :day) "
                      "ON CONFLICT(message_id, recipient_id) DO UPDATE SET "
                      "  queued_active_day = CASE WHEN %2 THEN excluded.queued_active_day ELSE %1.queued_active_day END;" ).arg( table, restart ) );
  for( auto it = removal_by_recipient.cbegin(); it != removal_by_recipient.cend(); ++it )
  {
    upsert_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
    upsert_query.bindValue( ":recipient_id", static_cast<qulonglong>( it.key() ) );
    if( is_reaction_table )
      upsert_query.bindValue( ":is_removal", it.value() ? 1 : 0 );
    upsert_query.bindValue( ":day", active_day );
    if( !upsert_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to save" << qPrintable( table ) << "of message id" << message_id << ":" << upsert_query.lastError().text();
      return false;
    }
  }
  return true;
}

/** @brief Every recipient in recipient_ids, mapped to is_removal: the shape writeOwedActRows() takes. */
QHash<VNumber, bool> owedTo( const VNumberSet& recipient_ids, bool is_removal )
{
  QHash<VNumber, bool> owed;
  for( VNumber recipient_id : recipient_ids )
    owed.insert( recipient_id, is_removal );
  return owed;
}

/** The savepoint the reactions' chat column takes when it joins an older file. */
const QString c_reactionsChatSavepointName = QStringLiteral( "beebeep_reactions_chat" );

/** The index the last reaction of every chat is read through: the chats by a skip-scan, then each chat's newest reaction. */
const QString c_reactionsChatIndexStatement = QStringLiteral( "CREATE INDEX IF NOT EXISTS idx_message_reactions_group ON message_reactions(group_id, reacted_at DESC);" );

/**
 * @brief Adds message_reactions.group_id to a database written before it existed, filled from each reaction's message, and builds its index.
 *
 * The same idempotent per-column step as messages.mentions_me above, plus
 * a backfill: a message never changes chat, so the copy taken once here is
 * right for ever (one primary-key probe per reaction, done inside one
 * savepoint with the column). The index is created on every open, after
 * the column is there: a fresh file has the column from CREATE TABLE and
 * only needs the index.
 * @return False if the columns could not be read or a statement failed.
 */
bool addMessageReactionsGroupIdColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "message_reactions" ), QStringLiteral( "group_id" ), has_column ) )
    return false;

  if( !has_column )
  {
    DatabaseSavepoint savepoint( db.connectionName(), c_reactionsChatSavepointName );
    if( !savepoint.isOpen() )
      return false;

    QSqlQuery alter_query( db );
    if( !alter_query.exec( "ALTER TABLE message_reactions ADD COLUMN group_id INTEGER NOT NULL DEFAULT 0;" ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to add message_reactions.group_id:" << alter_query.lastError().text();
      return false;
    }

    QSqlQuery backfill_query( db );
    if( !backfill_query.exec( "UPDATE message_reactions SET group_id = (SELECT group_id FROM messages WHERE id = message_id) WHERE group_id = 0;" ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to fill message_reactions.group_id from the messages:" << backfill_query.lastError().text();
      return false;
    }
    const int filled_rows = backfill_query.numRowsAffected();

    if( !savepoint.release() )
      return false;
    qCDebug( lcDatabase ) << "DatabaseMain added message_reactions.group_id, filled on" << filled_rows << "reaction(s)";
  }

  QSqlQuery index_query( db );
  if( !index_query.exec( c_reactionsChatIndexStatement ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create the reactions' chat index:" << index_query.lastError().text();
    return false;
  }
  return true;
}

/** The savepoint addFileTransfersVaultKindColumn() fills the new column in. */
const QString c_vaultKindSavepointName = QStringLiteral( "beebeep_vault_kind" );

/**
 * @brief Adds file_transfers.vault_kind to a database written before it existed, filled from is_voice_message.
 *
 * The same idempotent per-column step as message_reactions.group_id
 * above, with its backfill in one savepoint: a row that was a voice note
 * becomes VaultKind::Voice (stored plus one), every other row a person's
 * own file (0), which is what each one was. **is_voice_message stays in
 * such a file**, read by nothing: nothing is ever dropped.
 * @return False if the columns could not be read or a statement failed.
 */
bool addFileTransfersVaultKindColumn( QSqlDatabase& db )
{
  bool has_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "file_transfers" ), QStringLiteral( "vault_kind" ), has_column ) )
    return false;
  if( has_column )
    return true;

  bool has_voice_column = false;
  if( !DatabaseConnection::readHasColumn( db, QStringLiteral( "file_transfers" ), QStringLiteral( "is_voice_message" ), has_voice_column ) )
    return false;

  DatabaseSavepoint savepoint( db.connectionName(), c_vaultKindSavepointName );
  if( !savepoint.isOpen() )
    return false;

  QSqlQuery alter_query( db );
  if( !alter_query.exec( "ALTER TABLE file_transfers ADD COLUMN vault_kind INTEGER NOT NULL DEFAULT 0;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to add file_transfers.vault_kind:" << alter_query.lastError().text();
    return false;
  }

  int filled_rows = 0;
  if( has_voice_column )
  {
    QSqlQuery backfill_query( db );
    backfill_query.prepare( "UPDATE file_transfers SET vault_kind = :voice WHERE is_voice_message = 1;" );
    backfill_query.bindValue( ":voice", static_cast<int>( VaultKind::Voice ) + 1 );
    if( !backfill_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to fill file_transfers.vault_kind from is_voice_message:" << backfill_query.lastError().text();
      return false;
    }
    filled_rows = backfill_query.numRowsAffected();
  }

  if( !savepoint.release() )
    return false;
  qCDebug( lcDatabase ) << "DatabaseMain added file_transfers.vault_kind, a voice note on" << filled_rows << "row(s)";
  return true;
}

/**
 * @brief Runs a list of statements in order, stopping at the first that fails.
 * @param what What they build, for the log line of a failure.
 * @return False when one failed.
 */
bool execAll( QSqlDatabase& db, const QStringList& statements, const char* what )
{
  for( const QString& sql : statements )
  {
    QSqlQuery query( db );
    if( !query.exec( sql ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to create" << what << ":" << query.lastError().text() << "--" << sql;
      return false;
    }
  }
  return true;
}

/**
 * @brief The statements that create the messages family, its indexes included, on a file that has none of it.
 *
 * Every table `IF NOT EXISTS`: a file with the current shape runs them as
 * no-ops at each open.
 */
QStringList messageSchemaStatements()
{
  return {
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS messages ("
      "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
      "  message_uuid TEXT NOT NULL UNIQUE,"
      "  group_id INTEGER NOT NULL,"
      "  sender_id INTEGER NOT NULL,"
      "  timestamp INTEGER NOT NULL,"
      "  delivered_at INTEGER NOT NULL DEFAULT 0,"
      "  read_at INTEGER NOT NULL DEFAULT 0,"
      "  starred INTEGER NOT NULL DEFAULT 0,"
      "  voice_played INTEGER NOT NULL DEFAULT 0,"
      "  payload BLOB NOT NULL," // encrypted at rest; BLOB affinity is required, not cosmetic, or SQLite would coerce the ciphertext into text form and corrupt it
      "  mentions_me INTEGER NOT NULL DEFAULT 0," // a received group message that calls the local user: the unread mention counts read it, never the payload
      "  edited_at INTEGER NOT NULL DEFAULT 0," // the sender's latest edit, 0 = never edited
      "  deleted_at INTEGER NOT NULL DEFAULT 0," // deleted for everyone by its sender, 0 = not deleted
      "  change_shown_at INTEGER NOT NULL DEFAULT 0," // the latest edit or deletion for everyone on this installation's clock, information only
      "  written_here INTEGER NOT NULL DEFAULT 0," // this device wrote the row with another user as its sender: no read receipt names it
      "  call_length_ms INTEGER" // a ringing invitation's call here, never on the wire: NULL = none started, -1 = started and never closed, else its length
      ");" ),
    // The conversation's own order: a page, keyset paging, the last
    // message of a chat, and the chats themselves (c_chatsSkipScan).
    QStringLiteral( "CREATE INDEX IF NOT EXISTS idx_messages_page ON messages(group_id, timestamp DESC, id DESC);" ),
    // The unread rows only: counts and markRead never read anything else.
    QStringLiteral( "CREATE INDEX IF NOT EXISTS idx_messages_unread ON messages(group_id) WHERE %1;" ).arg( unreadCondition() ),
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_receipts ("
      "  message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
      "  recipient_id INTEGER NOT NULL,"
      "  state INTEGER NOT NULL,"
      "  delivered_at INTEGER NOT NULL DEFAULT 0,"
      "  read_at INTEGER NOT NULL DEFAULT 0,"
      "  waiting INTEGER NOT NULL DEFAULT 1,"
      "  queued_active_day INTEGER NOT NULL DEFAULT 0,"
      "  PRIMARY KEY (message_id, recipient_id)"
      ") WITHOUT ROWID;" ),
    // What is in flight, never the history: a pair leaves it once it waits for nothing.
    QStringLiteral( "CREATE INDEX IF NOT EXISTS idx_message_receipts_waiting ON message_receipts(recipient_id, message_id) WHERE waiting = 1;" ),
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_reactions ("
      "  message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
      "  reactor_id INTEGER NOT NULL,"
      "  emoji TEXT NOT NULL,"
      "  reacted_at INTEGER NOT NULL,"
      "  group_id INTEGER NOT NULL DEFAULT 0," // the message's chat, copied at the write: the last reaction per chat is one seek per chat, never a walk of the reactions
      "  PRIMARY KEY (message_id, reactor_id)"
      ") WITHOUT ROWID;" ),
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_reaction_outbox ("
      "  message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
      "  recipient_id INTEGER NOT NULL,"
      "  is_removal INTEGER NOT NULL,"
      "  queued_active_day INTEGER NOT NULL DEFAULT 0," // the act's day, what DatabaseMain::expireOwedActs() counts from; 0 until stamped
      "  PRIMARY KEY (message_id, recipient_id)"
      ") WITHOUT ROWID;" ),
    // An own message's latest edit, its deletion or its poll's closing,
    // still owed: its kind is the message's own (deleted_at, else a closed
    // poll, else an edit), so one row per recipient says it all.
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_change_outbox ("
      "  message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
      "  recipient_id INTEGER NOT NULL,"
      "  queued_active_day INTEGER NOT NULL DEFAULT 0," // as the reaction outbox's
      "  PRIMARY KEY (message_id, recipient_id)"
      ") WITHOUT ROWID;" ),
    // The local user's own vote on a poll, still owed: the vote itself is
    // in the poll's content, so one row per recipient says it all.
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_vote_outbox ("
      "  message_id INTEGER NOT NULL REFERENCES messages(id) ON DELETE CASCADE,"
      "  recipient_id INTEGER NOT NULL,"
      "  queued_active_day INTEGER NOT NULL DEFAULT 0," // as the reaction outbox's
      "  PRIMARY KEY (message_id, recipient_id)"
      ") WITHOUT ROWID;" ),
    // The received messages deleted here: a copy their sender sends again
    // is known by its mark. No row names a message, a person or a chat.
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS deleted_messages ("
      "  mark BLOB PRIMARY KEY," // deletedMessageMark()
      "  active_day INTEGER NOT NULL DEFAULT 0," // the day it was deleted, what expireDeletedMessageMarks() counts from; 0 until stamped
      "  was_read INTEGER NOT NULL DEFAULT 0" // read before it was deleted: what a sender who missed our read is answered
      ") WITHOUT ROWID;" ),
    QStringLiteral( "CREATE INDEX IF NOT EXISTS idx_deleted_messages_day ON deleted_messages(active_day);" ),
    // A message its chat's rule makes due, held by something still pending
    // (MessageRetention): since which active day, so that it is not for ever.
    QStringLiteral(
      "CREATE TABLE IF NOT EXISTS message_pending_holds ("
      "  message_id INTEGER PRIMARY KEY REFERENCES messages(id) ON DELETE CASCADE,"
      "  since_active_day INTEGER NOT NULL"
      ");" )
  };
}

/** Bytes of a mark: far past any chance of two messages sharing one. */
constexpr int c_deletedMessageMarkBytes = 16;

/**
 * @brief What is kept of a message deleted here: a hash of its uuid and its sender's, from which neither is read back.
 *
 * **The sender is in it**: another person's message under the same uuid is
 * another message, and must be neither swallowed nor acknowledged.
 */
QByteArray deletedMessageMark( const QUuid& message_uuid, const QUuid& sender_uuid )
{
  return QCryptographicHash::hash( sender_uuid.toRfc4122() + message_uuid.toRfc4122(), QCryptographicHash::Sha256 ).left( c_deletedMessageMarkBytes );
}

}

DatabaseMain::DatabaseMain()
  : m_connection( QStringLiteral( "MMSQL-Data" ) )
{
}

DatabaseMain::~DatabaseMain()
{
  DatabaseMain::close();
}

bool DatabaseMain::open( const QString& db_path, const QByteArray& password )
{
  // Whatever fails below and says nothing finer: the file cannot be used here.
  m_lastOpenFailure = DatabaseOpenFailure::CannotOpen;

  // No password, no database: not even an empty file is made. The keyring
  // did not give it, so it is the wrong password as far as the person can
  // act on it (retry with the one remembered, or start fresh).
  if( password.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refusing to open" << LogText::ownPath( db_path ) << "without a password";
    m_lastOpenFailure = DatabaseOpenFailure::WrongPassword;
    return false;
  }

  // **Deliberately closed on every refusal**: a file this open refused is
  // never written by anything after it either -- not a sweep of the day,
  // not a write already posted.
  auto close_unless_opened = qScopeGuard( [ this ]() { DatabaseMain::close(); } );
  m_cipher.clearKey();

  // Before a byte is written, the journal's and the vacuum's included: a
  // newer build's file, or one under another password, is left exactly as it was.
  if( !judgeBeforeWriting( db_path, password ) )
    return false;

  if( !m_connection.open( db_path ) )
    return false;

  if( !checkMinimumReader( m_connection ) )
    return false;

  if( !initializeSchema() )
    return false;

  QByteArray salt;
  if( !loadOrCreateEncryptionSalt( salt ) )
    return false;

  if( !resolvePassword( password, salt ) )
    return false;

  // After the password: a wrong one must leave the file exactly as it was.
  if( !initializeMessageSchema() || !writeMinimumReaderIfAbsent() )
    return false;

  close_unless_opened.dismiss();
  m_lastOpenFailure = DatabaseOpenFailure::None;
  return true;
}

bool DatabaseMain::judgeBeforeWriting( const QString& db_path, const QByteArray& password )
{
  const QFileInfo file( db_path );
  if( db_path == QStringLiteral( ":memory:" ) || !file.exists() || file.isDir() || file.size() == 0 )
    return true; // nothing there that could be anybody else's (a folder fails at the open, as before)

  DatabaseConnection reader( QStringLiteral( "MMSQL-Data-Verdict" ) );
  if( !reader.openForReading( db_path ) )
    return false;
  if( !checkMinimumReader( reader ) )
    return false;

  QByteArray salt;
  switch( reader.readMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
  {
  case DatabaseConnection::MetaRead::NotFound:
    return true; // a file whose first open did not finish: nothing to judge yet
  case DatabaseConnection::MetaRead::Error:
    return !metaTableExists( reader ); // no db_meta at all: the same
  case DatabaseConnection::MetaRead::Found:
    break;
  }
  if( !DatabaseCipher::isValidSalt( salt ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain found a malformed encryption salt in" << c_metaTableName << "(" << salt.size() << "bytes) -- refusing to open";
    return false;
  }

  QByteArray stored_canary;
  switch( reader.readMetaValue( c_metaTableName, c_canaryMetaKey, stored_canary ) )
  {
  case DatabaseConnection::MetaRead::NotFound:
    return true;
  case DatabaseConnection::MetaRead::Error:
    return false;
  case DatabaseConnection::MetaRead::Found:
    break;
  }
  return judgeCanary( stored_canary, password, salt );
}

bool DatabaseMain::metaTableExists( const DatabaseConnection& connection )
{
  QSqlQuery exists_query( connection.database() );
  return exists_query.exec( QStringLiteral( "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = '%1';" ).arg( c_metaTableName ) )
         && exists_query.next();
}

bool DatabaseMain::judgeCanary( const QByteArray& stored_canary, const QByteArray& password, const QByteArray& salt )
{
  // A canary a later build sealed, or one no BeeBEEP sealed (damaged), is no password's fault: classified before any key is tried.
  switch( SecurityManager::classifyDatabaseBlob( stored_canary, DatabaseSealContext::c_format ) )
  {
  case SecurityManager::DatabaseBlobFormat::Newer:
    qCWarning( lcDatabase ) << "DatabaseMain refusing a file written by a newer build: its canary is of a format this build does not know -- nothing was changed";
    m_lastOpenFailure = DatabaseOpenFailure::NewerBuild;
    return false;

  case SecurityManager::DatabaseBlobFormat::Foreign:
    // **Deliberately never "wrong password"**: that screen offers a fresh start, and the rest of the file may be good.
    qCWarning( lcDatabase ) << "DatabaseMain refusing a file whose canary is damaged (" << stored_canary.size() << "bytes) -- nothing was changed";
    m_lastOpenFailure = DatabaseOpenFailure::CannotOpen;
    return false;

  case SecurityManager::DatabaseBlobFormat::Older:
    // **Deliberately the gentler road**: an earlier format of ours and a damaged byte look the same here; age is far
    // the likelier, and its key fails as a wrong password would -- the recovery screen, whose fresh start sets the file aside.
  case SecurityManager::DatabaseBlobFormat::Ours:
    break;
  }

  // Keyed before the check on purpose -- see resolvePassword()'s own doc comment.
  m_cipher.setKey( password, salt );
  if( !m_cipher.opensCanary( stored_canary ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain wrong password -- canary mismatch, refusing to open";
    m_cipher.clearKey();
    m_lastOpenFailure = DatabaseOpenFailure::WrongPassword;
    return false;
  }
  return true;
}

DatabaseOpenFailure DatabaseMain::lastOpenFailure() const
{
  return m_lastOpenFailure;
}

DatabaseMain::MinimumReader DatabaseMain::readMinimumReader( const DatabaseConnection& connection )
{
  QSqlDatabase db = connection.database();
  {
    QSqlQuery exists_query( db );
    if( !exists_query.exec( QStringLiteral( "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = '%1';" ).arg( c_metaTableName ) ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to look for" << c_metaTableName << ":" << exists_query.lastError().text();
      return MinimumReader::Error;
    }
    if( !exists_query.next() )
      return MinimumReader::NoMetaTable;
  }

  QByteArray stored;
  switch( connection.readMetaValue( c_metaTableName, c_minimumReaderMetaKey, stored ) )
  {
  case DatabaseConnection::MetaRead::NotFound:
    return MinimumReader::NotFound;

  case DatabaseConnection::MetaRead::Error:
    return MinimumReader::Error;

  case DatabaseConnection::MetaRead::Found:
    break;
  }

  bool ok = false;
  const int minimum_reader = stored.trimmed().toInt( &ok );
  if( !ok )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot read a minimum reader of" << stored.left( 32 ) << "-- this build is" << c_readerVersion;
    return MinimumReader::NotANumber;
  }
  if( minimum_reader > c_readerVersion )
  {
    qCWarning( lcDatabase ) << "DatabaseMain found a file written by a newer build: its minimum reader is" << minimum_reader << "and this build is" << c_readerVersion;
    return MinimumReader::Newer;
  }
  return MinimumReader::Readable;
}

bool DatabaseMain::checkMinimumReader( const DatabaseConnection& connection )
{
  switch( readMinimumReader( connection ) )
  {
  case MinimumReader::Readable:
  case MinimumReader::NoMetaTable: // a brand-new file
  case MinimumReader::NotFound:    // written before the key existed, or by this build before its first open finished
    return true;

  case MinimumReader::Error:
    return false;

  case MinimumReader::Newer:
  case MinimumReader::NotANumber: // **deliberately never guessed**: a value this build cannot read was written by a later one
    break;
  }
  qCWarning( lcDatabase ) << "DatabaseMain refusing a file written by a newer build -- nothing was changed";
  m_lastOpenFailure = DatabaseOpenFailure::NewerBuild;
  return false;
}

bool DatabaseMain::writeMinimumReaderIfAbsent()
{
  QByteArray stored;
  switch( m_connection.readMetaValue( c_metaTableName, c_minimumReaderMetaKey, stored ) )
  {
  case DatabaseConnection::MetaRead::Found:
    return true; // never lowered: checkMinimumReader() let this build in

  case DatabaseConnection::MetaRead::Error:
    return false;

  case DatabaseConnection::MetaRead::NotFound:
    break;
  }
  return m_connection.writeMetaValue( c_metaTableName, c_minimumReaderMetaKey, QByteArray::number( c_readerVersion ) );
}

void DatabaseMain::close()
{
  m_connection.close();
  m_cipher.clearKey();
  m_openedSynchronous = -1;

  // In-memory, reopen-losable by design -- same shape as Core's own
  // m_pendingDeliveryAcks/m_inbox. A fresh open() always starts assuming
  // normal (non-degraded) availability, re-evaluated on the very first
  // write or sweep.
  m_dbWritesDegraded = false;
  m_pendingChatMessages.clear();
  m_pendingChatMessageOrder.clear();
  m_heldOperations.clear();
  m_pendingUsers.clear();
  m_pendingGroups.clear();
  m_pendingChatDrafts.clear();
  m_pendingPresetMessages.clear();
  m_pendingPresetMessageOrder.reset();
}

bool DatabaseMain::beginWriteBatch()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;

  if( !db.transaction() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain could not open a write batch:" << db.lastError().text() << "-- its writes commit one by one";
    return false;
  }
  return true;
}

bool DatabaseMain::commitWriteBatch()
{
  QSqlDatabase db = m_connection.database();
  if( commitTransaction( db ) )
    return true;

  qCWarning( lcDatabase ) << "DatabaseMain failed to commit a write batch:" << db.lastError().text() << "-- rolled back, none of its writes is durable";
  db.rollback();
  return false;
}

bool DatabaseMain::commitTransaction( QSqlDatabase& db )
{
  return db.commit();
}

bool DatabaseMain::setSynchronousNormal( bool normal )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;

  QSqlQuery query( db );
  if( m_openedSynchronous < 0 )
  {
    if( !query.exec( QStringLiteral( "PRAGMA synchronous;" ) ) || !query.next() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain could not read its synchronous setting:" << query.lastError().text();
      return false;
    }
    m_openedSynchronous = query.value( 0 ).toInt();
    query.finish();
  }

  const int wanted = normal ? 1 : m_openedSynchronous; // 1 is NORMAL
  if( !query.exec( QStringLiteral( "PRAGMA synchronous=%1;" ).arg( wanted ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain could not set synchronous to" << wanted << ":" << query.lastError().text();
    return false;
  }
  qCWarning( lcDatabase ) << "DatabaseMain synchronous is now" << wanted << ( normal ? "(NORMAL: a measurement's switch, a power cut may lose acknowledged writes)" : "(as opened)" );
  return true;
}

void DatabaseMain::setDeleteTaskLog( DeleteTaskLog* log )
{
  m_connection.setDeleteTaskLog( log );
}

DeleteMeasure DatabaseMain::beginDelete( DeleteTaskLog::Kind kind )
{
  return m_connection.beginDelete( kind );
}

qint64 DatabaseMain::reclaimFreedPages( int max_msecs )
{
  return m_connection.reclaimFreedPages( max_msecs );
}

qint64 DatabaseMain::reclaimOnePass()
{
  return m_connection.reclaimOnePass();
}

qint64 DatabaseMain::freePagesLeft() const
{
  return m_connection.freePagesLeft();
}

bool DatabaseMain::emptyWal()
{
  return m_connection.emptyWal();
}

qint64 DatabaseMain::walFileSize() const
{
  return m_connection.walFileSize();
}

void DatabaseMain::setSecureDelete( bool on )
{
  m_connection.setSecureDelete( on );
}

void DatabaseMain::settleOwedCheckpoint()
{
  m_connection.settleOwedCheckpoint();
}

bool DatabaseMain::snapshotInto( const QString& target_path )
{
  return m_connection.snapshotInto( target_path );
}

QSet<QByteArray> DatabaseMain::loadVaultContentHashes()
{
  QSet<QByteArray> hashes;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the vault hashes on closed database";
    return hashes;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT DISTINCT content_hash FROM file_transfers WHERE vault_kind <> 0;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the vault hashes:" << query.lastError().text();
    return hashes;
  }
  while( query.next() )
    hashes.insert( query.value( 0 ).toByteArray() );
  return hashes;
}

QSet<QByteArray> DatabaseMain::loadAttachmentContentHashes()
{
  QSet<QByteArray> hashes;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the attachment hashes on closed database";
    return hashes;
  }

  // Every row but a voice note's: a picture BeeBEEP made (a screenshot, a
  // reduced or converted copy) keeps its thumbnail as a person's own does.
  QSqlQuery query( db );
  query.prepare( "SELECT DISTINCT content_hash FROM file_transfers WHERE vault_kind <> :voice;" );
  query.bindValue( ":voice", static_cast<int>( VaultKind::Voice ) + 1 );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the attachment hashes:" << query.lastError().text();
    return hashes;
  }
  while( query.next() )
    hashes.insert( query.value( 0 ).toByteArray() );
  return hashes;
}

qint64 DatabaseMain::availableBytesForOwnPath() const
{
  if( !m_connection.isOpen() )
    return -1;

  return DiskSpace::availableBytes( m_connection.databasePath() );
}

bool DatabaseMain::loadOrCreateEncryptionSalt( QByteArray& out_salt )
{
  QByteArray salt;
  switch( m_connection.readMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) )
  {
  case DatabaseConnection::MetaRead::Found:
    if( !DatabaseCipher::isValidSalt( salt ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain found a malformed encryption salt in" << c_metaTableName << "(" << salt.size() << "bytes) -- refusing to open";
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

  qCWarning( lcDatabase ) << "DatabaseMain could not read its encryption salt -- refusing to open";
  return false;
}

void DatabaseMain::setLowDiskHoldBounds( int own_max, int per_sender )
{
  m_lowDiskHoldOwnMax = std::max( 1, own_max );
  m_lowDiskHoldPerSender = std::max( 1, per_sender );
}

bool DatabaseMain::updateDegradedTierAndCheck()
{
  const qint64 available = availableBytesForOwnPath();
  if( available < 0 )
  {
    m_dbWritesDegraded = false; // unknown -> fail open, same DiskSpace philosophy already established
    return false;
  }

  const qint64 threshold = m_dbWritesDegraded ? c_dbWriteRecoveryFreeBytes : c_dbWriteMinimumFreeBytes;
  m_dbWritesDegraded = available < threshold;
  return m_dbWritesDegraded;
}

void DatabaseMain::enqueuePendingChatMessage( const ChatMessage& message )
{
  const QUuid uuid = message.messageUuid();

  // **A held message is never replaced by a later copy of itself**: every
  // change since it was held patched the held copy (runOperation()), so
  // the copy here is the freshest; a later save of the same message is
  // only its low-disk echo, written before those changes.
  if( m_pendingChatMessages.contains( uuid ) )
    return;

  // **The user's own are never pushed out by anyone else's** (they have no other copy; an incoming message evicted
  // has no receipt, and its sender sends it again). Each bound evicts within its own kind: the user's own past their
  // bound, a sender's past its share, the incoming past the total -- the oldest of the largest holder.
  // What has no other copy: the user's own, and a row this device wrote for itself (a missed attempt, a room's
  // preview) -- nobody sends those again.
  const auto hasNoOtherCopy = []( const ChatMessage& held ) { return held.senderId() == ID_LOCAL_USER || held.isWrittenHere(); };
  const bool is_own = hasNoOtherCopy( message );
  const auto evict = [ this ]( const QUuid& gone, bool own )
  {
    m_pendingChatMessages.remove( gone );
    m_pendingChatMessageOrder.removeOne( gone );
    m_lastEvictedFromHold.append( gone );
    if( own )
      m_lastOwnEvictedFromHold = true;
  };
  const auto oldestOf = [ this ]( const std::function<bool( const ChatMessage& )>& wanted ) -> QUuid
  {
    for( const QUuid& held : std::as_const( m_pendingChatMessageOrder ) )
    {
      if( wanted( m_pendingChatMessages.value( held ) ) )
        return held;
    }
    return QUuid();
  };
  if( is_own )
  {
    const qsizetype own_held = std::ranges::count_if( m_pendingChatMessages, hasNoOtherCopy );
    if( own_held >= m_lowDiskHoldOwnMax )
    {
      const QUuid gone = oldestOf( hasNoOtherCopy );
      qCWarning( lcDatabase ) << "DatabaseMain low-disk hold: the user's own messages past" << m_lowDiskHoldOwnMax << "-- their oldest not-yet-saved one" << gone
                               << "is lost to accept" << uuid;
      evict( gone, true );
    }
  }
  else
  {
    const VNumber sender = message.senderId();
    QHash<VNumber, int> held_by;
    for( const ChatMessage& held : std::as_const( m_pendingChatMessages ) )
    {
      if( !hasNoOtherCopy( held ) )
        ++held_by[ held.senderId() ];
    }
    if( held_by.value( sender ) >= m_lowDiskHoldPerSender )
    {
      evict( oldestOf( [ sender, &hasNoOtherCopy ]( const ChatMessage& held ) { return !hasNoOtherCopy( held ) && held.senderId() == sender; } ), false );
    }
    else
    {
      const int incoming_held = std::accumulate( held_by.cbegin(), held_by.cend(), 0 );
      if( incoming_held >= c_maxPendingChatMessages )
      {
        // The largest holder gives way (the longest waiting among equals): never the newcomer's share.
        VNumber largest = ID_INVALID;
        int most = -1;
        for( const QUuid& held : std::as_const( m_pendingChatMessageOrder ) )
        {
          const ChatMessage& candidate = m_pendingChatMessages[ held ];
          if( !hasNoOtherCopy( candidate ) && held_by.value( candidate.senderId() ) > most )
          {
            most = held_by.value( candidate.senderId() );
            largest = candidate.senderId();
          }
        }
        evict( oldestOf( [ largest, &hasNoOtherCopy ]( const ChatMessage& held ) { return !hasNoOtherCopy( held ) && held.senderId() == largest; } ), false );
      }
    }
  }
  m_pendingChatMessageOrder.append( uuid );

  m_pendingChatMessages.insert( uuid, message );
}

bool DatabaseMain::initializeSchema()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot initialize schema on closed database";
    return false;
  }

  // WAL/incremental-auto-vacuum pragmas already applied by
  // DatabaseConnection::open() before this is ever called.

  // A small, generic key/value metadata table -- today holds only this
  // database's own persisted encryption salt (see
  // loadOrCreateEncryptionSalt()), but doubles as the hook for a future
  // schema-version marker, without building the rest of that migration
  // machinery now.
  QSqlQuery create_meta_table_query( db );
  const QString sql_create_meta_table =
    "CREATE TABLE IF NOT EXISTS db_meta ("
    "  key TEXT PRIMARY KEY,"
    "  value BLOB NOT NULL"
    ");";

  if( !create_meta_table_query.exec( sql_create_meta_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create db_meta table:" << create_meta_table_query.lastError().text();
    return false;
  }

  // The messages family is created by initializeMessageSchema(), once the
  // password is known to be right.

  QSqlQuery create_users_table_query( db );
  const QString sql_create_users_table =
    "CREATE TABLE IF NOT EXISTS users ("
    "  id INTEGER PRIMARY KEY,"
    "  uuid TEXT NOT NULL UNIQUE,"
    "  last_modified INTEGER NOT NULL,"
    "  last_connection INTEGER NOT NULL DEFAULT 0," // dedicated, queryable column -- see saveUser()'s own comment on why this isn't just left inside payload
    "  payload BLOB NOT NULL" // encrypted at rest; BLOB affinity is required, not cosmetic, or SQLite would coerce the ciphertext into text form and corrupt it
    ");";

  if( !create_users_table_query.exec( sql_create_users_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create users table:" << create_users_table_query.lastError().text();
    return false;
  }

  QSqlQuery create_groups_table_query( db );
  const QString sql_create_groups_table =
    "CREATE TABLE IF NOT EXISTS groups ("
    "  id INTEGER PRIMARY KEY,"
    "  uuid TEXT NOT NULL UNIQUE,"
    "  last_modified INTEGER NOT NULL,"
    "  payload BLOB NOT NULL" // encrypted at rest, like the users' payload above
    ");";

  if(!create_groups_table_query.exec( sql_create_groups_table ))
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create groups table:" << create_groups_table_query.lastError().text();
    return false;
  }

  // Never encrypted, unlike messages/users/groups.payload -- see this
  // table's own doc comment in DatabaseInterface.h. Composite primary
  // key: a group-chat attachment tracks one independent transfer per
  // recipient, so (message_uuid, peer_uuid) alone is not unique --
  // direction completes it. The attachment's message is named by its
  // uuid, never by its row id: a transfer row is created before the
  // messages family is and outlives the message's deletion by design.
  QSqlQuery create_file_transfers_table_query( db );
  const QString sql_create_file_transfers_table =
    "CREATE TABLE IF NOT EXISTS file_transfers ("
    "  message_uuid     TEXT NOT NULL,"
    "  peer_uuid        TEXT NOT NULL,"
    "  direction        INTEGER NOT NULL,"
    "  payload          BLOB NOT NULL,"
    "  content_hash     BLOB NOT NULL,"
    "  file_size        INTEGER NOT NULL,"
    "  bytes_checkpoint INTEGER NOT NULL DEFAULT 0,"
    "  state            INTEGER NOT NULL,"
    "  updated_at       INTEGER NOT NULL,"
    "  vault_kind       INTEGER NOT NULL DEFAULT 0,"
    "  offered_active_day INTEGER NOT NULL DEFAULT 0,"
    "  reject_reason    INTEGER NOT NULL DEFAULT -1,"
    "  held_by          INTEGER NOT NULL DEFAULT 0,"
    "  PRIMARY KEY (message_uuid, peer_uuid, direction)"
    ");";

  if( !create_file_transfers_table_query.exec( sql_create_file_transfers_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create file_transfers table:" << create_file_transfers_table_query.lastError().text();
    return false;
  }

  // Backs findCompletedFileTransferByContentHash()'s own dedup lookup --
  // without this, that query would degrade to a full table scan as
  // completed transfers accumulate.
  QSqlQuery create_file_transfers_hash_index_query( db );
  const QString sql_create_file_transfers_hash_index =
    "CREATE INDEX IF NOT EXISTS idx_file_transfers_hash ON file_transfers(content_hash);";

  if( !create_file_transfers_hash_index_query.exec( sql_create_file_transfers_hash_index ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create file_transfers hash index:" << create_file_transfers_hash_index_query.lastError().text();
    return false;
  }

  // Backs loadActiveFileTransfers()'s own "everything still Requesting/
  // Transferring/Paused" scan -- the reconnect/app-restart resume path.
  QSqlQuery create_file_transfers_state_index_query( db );
  const QString sql_create_file_transfers_state_index =
    "CREATE INDEX IF NOT EXISTS idx_file_transfers_state ON file_transfers(state);";

  if( !create_file_transfers_state_index_query.exec( sql_create_file_transfers_state_index ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create file_transfers state index:" << create_file_transfers_state_index_query.lastError().text();
    return false;
  }

  // What BeeBEEP made, by kind, is younger than the table.
  if( !addFileTransfersVaultKindColumn( db ) )
    return false;

  // A peer's rows by direction, state and age: the final acks a connection
  // sends again (loadCompletedDownloadsFrom()).
  QSqlQuery create_file_transfers_peer_index_query( db );
  const QString sql_create_file_transfers_peer_index =
    "CREATE INDEX IF NOT EXISTS idx_file_transfers_peer ON file_transfers(peer_uuid, direction, state, updated_at);";

  if( !create_file_transfers_peer_index_query.exec( sql_create_file_transfers_peer_index ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create file_transfers peer index:" << create_file_transfers_peer_index_query.lastError().text();
    return false;
  }

  // Never encrypted, same reasoning as file_transfers above -- an IP:port
  // pair is not sensitive message content. Composite primary key: a
  // multi-homed peer (or an IPv6 host with several simultaneously live
  // addresses of different scope) can legitimately have more than one row,
  // see KnownAddress's own class comment.
  QSqlQuery create_known_addresses_table_query( db );
  const QString sql_create_known_addresses_table =
    "CREATE TABLE IF NOT EXISTS known_addresses ("
    "  user_uuid         TEXT NOT NULL,"
    "  host_address      TEXT NOT NULL,"
    "  host_port         INTEGER NOT NULL,"
    "  last_connected_at INTEGER NOT NULL,"
    "  PRIMARY KEY (user_uuid, host_address, host_port)"
    ");";

  if( !create_known_addresses_table_query.exec( sql_create_known_addresses_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create known_addresses table:" << create_known_addresses_table_query.lastError().text();
    return false;
  }

  // The name a row was reached by is younger than the table, like the
  // file_transfers columns above.
  if( !addKnownAddressesHostNameColumn( db ) )
    return false;
  // Whether the person typed the row, younger still.
  if( !addKnownAddressesOriginColumn( db ) )
    return false;

  // **Who is blocked, by name, is sealed**; the uuid and the time stay
  // clear (a lookup by peer reads the uuid). A row whose names do not open
  // still blocks: only the names are lost. One row per blocked peer (unlike
  // known_addresses, a single peer has no legitimate reason to appear
  // twice), so user_uuid alone is the primary key.
  QSqlQuery create_blocked_users_table_query( db );
  const QString sql_create_blocked_users_table =
    "CREATE TABLE IF NOT EXISTS blocked_users ("
    "  user_uuid    TEXT PRIMARY KEY,"
    "  blocked_at   INTEGER NOT NULL,"
    "  payload      BLOB NOT NULL"
    ");";

  if( !create_blocked_users_table_query.exec( sql_create_blocked_users_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create blocked_users table:" << create_blocked_users_table_query.lastError().text();
    return false;
  }

  // **The networks table of the 5.99 betas is dropped, not kept**: each row
  // held a network this installation had joined -- its fingerprint (a
  // gateway's MAC, a Wi-Fi's name), its name, when it was first and last
  // seen -- a location history that nothing reads any more and that must
  // not stay on disk. A failure is only logged: nothing depends on it.
  QSqlQuery drop_networks_table_query( db );
  if( !drop_networks_table_query.exec( "DROP TABLE IF EXISTS networks;" ) )
    qCWarning( lcDatabase ) << "DatabaseMain failed to drop the networks table of earlier builds:" << drop_networks_table_query.lastError().text();

  // Encrypted: the groups we are joining. One row per
  // group uuid.
  QSqlQuery create_group_acceptances_table_query( db );
  const QString sql_create_group_acceptances_table =
    "CREATE TABLE IF NOT EXISTS group_acceptances ("
    "  group_uuid TEXT PRIMARY KEY,"
    "  payload    BLOB NOT NULL"
    ");";

  if( !create_group_acceptances_table_query.exec( sql_create_group_acceptances_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create group_acceptances table:" << create_group_acceptances_table_query.lastError().text();
    return false;
  }

  // Encrypted like the group acceptances: a plugin's Durable messages
  // awaiting their receipt. One row per (session, recipient, sequence).
  QSqlQuery create_plugin_outbox_table_query( db );
  const QString sql_create_plugin_outbox_table =
    "CREATE TABLE IF NOT EXISTS plugin_outbox ("
    "  session_uuid   TEXT NOT NULL,"
    "  recipient_uuid TEXT NOT NULL,"
    "  sequence       INTEGER NOT NULL,"
    "  payload        BLOB NOT NULL,"
    "  PRIMARY KEY (session_uuid, recipient_uuid, sequence)"
    ");";

  if( !create_plugin_outbox_table_query.exec( sql_create_plugin_outbox_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create plugin_outbox table:" << create_plugin_outbox_table_query.lastError().text();
    return false;
  }

  // Encrypted the same way: the record of every persistent plugin
  // session, one row per session uuid.
  QSqlQuery create_plugin_sessions_table_query( db );
  const QString sql_create_plugin_sessions_table =
    "CREATE TABLE IF NOT EXISTS plugin_sessions ("
    "  session_uuid TEXT PRIMARY KEY,"
    "  payload      BLOB NOT NULL"
    ");";

  if( !create_plugin_sessions_table_query.exec( sql_create_plugin_sessions_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create plugin_sessions table:" << create_plugin_sessions_table_query.lastError().text();
    return false;
  }

  // Encrypted the same way: the composer's unsent text, one row per chat.
  // group_id is the local chat id the messages table uses.
  QSqlQuery create_chat_drafts_table_query( db );
  const QString sql_create_chat_drafts_table =
    "CREATE TABLE IF NOT EXISTS chat_drafts ("
    "  group_id   INTEGER PRIMARY KEY,"
    "  updated_at INTEGER NOT NULL,"
    "  payload    BLOB NOT NULL"
    ");";

  if( !create_chat_drafts_table_query.exec( sql_create_chat_drafts_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create chat_drafts table:" << create_chat_drafts_table_query.lastError().text();
    return false;
  }

  // Encrypted the same way: the user's ready-made texts, in the user's
  // order (position 0 first). The id is minted by PresetMessageList.
  QSqlQuery create_preset_messages_table_query( db );
  const QString sql_create_preset_messages_table =
    "CREATE TABLE IF NOT EXISTS preset_messages ("
    "  id       INTEGER PRIMARY KEY,"
    "  position INTEGER NOT NULL,"
    "  payload  BLOB NOT NULL"
    ");";

  if( !create_preset_messages_table_query.exec( sql_create_preset_messages_table ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to create preset_messages table:" << create_preset_messages_table_query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::initializeMessageSchema()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot create the messages tables on closed database";
    return false;
  }

  bool table_exists = false;
  {
    QSqlQuery exists_query( db );
    if( !exists_query.exec( "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'messages';" ) )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to look for the messages table:" << exists_query.lastError().text();
      return false;
    }
    table_exists = exists_query.next();
  }

  QByteArray stored_version;
  const DatabaseConnection::MetaRead version_read = m_connection.readMetaValue( c_metaTableName, c_schemaVersionMetaKey, stored_version );
  if( version_read == DatabaseConnection::MetaRead::Error )
    return false;

  if( table_exists )
  {
    // **Nothing is ever dropped**: no release before this one has messages
    // to convert, and a later build's are opened as they are -- fields only
    // grow, every column this one knows being there. A version that is not
    // a number was written by a later build that changed the key's meaning.
    if( version_read == DatabaseConnection::MetaRead::Found )
    {
      bool ok = false;
      const int stored_version_number = stored_version.trimmed().toInt( &ok );
      if( !ok )
      {
        qCWarning( lcDatabase ) << "DatabaseMain refusing messages whose schema version is not a number:" << stored_version.left( 32 );
        m_lastOpenFailure = DatabaseOpenFailure::NewerBuild;
        return false;
      }
      if( stored_version_number > c_messagesSchemaVersion )
        qCWarning( lcDatabase ) << "DatabaseMain opens messages written by a newer build (schema version" << stored_version_number << ") as they are";
    }
    else if( !m_connection.writeMetaValue( c_metaTableName, c_schemaVersionMetaKey, QByteArray::number( c_messagesSchemaVersion ) ) )
      return false;
    return addMessagesChangeColumns( db ) && execAll( db, messageSchemaStatements(), "the messages tables" ) && addMessagesMentionsMeColumn( db )
           && addMessagesWrittenHereColumn( db ) && addMessagesCallLengthColumn( db ) && addMessageReactionsGroupIdColumn( db ) && addOwedActsQueuedDayColumns( db );
  }

  DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSchemaSavepointName );
  if( !savepoint.isOpen() )
    return false;

  if( !execAll( db, messageSchemaStatements(), "the messages tables" ) || !addMessagesWrittenHereColumn( db ) || !addMessageReactionsGroupIdColumn( db ) )
    return false;

  if( !m_connection.writeMetaValue( c_metaTableName, c_schemaVersionMetaKey, QByteArray::number( c_messagesSchemaVersion ) ) )
    return false;

  return savepoint.release();
}

bool DatabaseMain::writeCanary()
{
  const QByteArray encrypted_canary = m_cipher.makeCanary();
  if( encrypted_canary.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt a fresh canary";
    return false;
  }

  if( !m_connection.writeMetaValue( c_metaTableName, c_canaryMetaKey, encrypted_canary ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to persist the encryption canary";
    return false;
  }

  return true;
}

bool DatabaseMain::resolvePassword( const QByteArray& candidate_password, const QByteArray& salt )
{
  QByteArray stored_canary;
  const DatabaseConnection::MetaRead canary_read = m_connection.readMetaValue( c_metaTableName, c_canaryMetaKey, stored_canary );
  if( canary_read == DatabaseConnection::MetaRead::Error )
    return false; // never taken for a brand-new file: a canary written now would replace the real one

  // Already judged before the writing open (judgeBeforeWriting()), the key kept: not derived twice.
  if( canary_read == DatabaseConnection::MetaRead::Found )
    return m_cipher.hasKey() || judgeCanary( stored_canary, candidate_password, salt );

  // No canary yet: a brand-new database.
  m_cipher.setKey( candidate_password, salt );
  return writeCanary();
}

bool DatabaseMain::keyReaderCipher( const DatabaseConnection& reader, const QByteArray& password, DatabaseCipher& cipher )
{
  cipher.clearKey();

  QByteArray salt;
  QByteArray stored_canary;
  if( reader.readMetaValue( c_metaTableName, c_encryptionSaltMetaKey, salt ) != DatabaseConnection::MetaRead::Found || !DatabaseCipher::isValidSalt( salt )
      || reader.readMetaValue( c_metaTableName, c_canaryMetaKey, stored_canary ) != DatabaseConnection::MetaRead::Found )
  {
    qCWarning( lcDatabase ) << "DatabaseMain found no salt or canary for a reader of" << LogText::ownPath( reader.databasePath() );
    return false;
  }

  if( password.isEmpty() )
    return false;
  cipher.setKey( password, salt );
  if( cipher.opensCanary( stored_canary ) )
    return true;

  cipher.clearKey();
  return false;
}

QByteArray DatabaseMain::encryptPayload( const QByteArray& plaintext_json, const DatabaseSealContext& context ) const
{
  return m_cipher.encrypt( plaintext_json, context );
}

QJsonDocument DatabaseMain::decryptPayloadToJson( const QByteArray& encrypted_blob, const DatabaseSealContext& context ) const
{
  const QByteArray plaintext_json = m_cipher.decrypt( encrypted_blob, context );
  if( plaintext_json.isNull() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to decrypt a stored payload -- wrong password, corrupted row, a value moved from another place, or a format before this one";
    return QJsonDocument();
  }

  return QJsonDocument::fromJson( plaintext_json );
}

ChatMessageSaveOutcome DatabaseMain::rawSaveChatMessage( const ChatMessage& message, int queued_active_day )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save message on closed database";
    return {};
  }

  const qint64 timestamp_msecs = message.timestamp().isValid() ? message.timestamp().toMSecsSinceEpoch() : qint64( 0 );
  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( message.toJsonObject() ).toJson( QJsonDocument::Compact ),
                                                       DatabaseSealContext::forMessage( message.messageUuid(), message.groupId(), message.senderId(), timestamp_msecs ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt message" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) ) << "-- not saving it";
    return {};
  }

  // A received message's one receipt is the local user's own: kept in the
  // row, never as a recipient row.
  qint64 delivered_at_msecs = 0;
  qint64 read_at_msecs = 0;
  if( message.senderId() != ID_LOCAL_USER )
  {
    const RecipientInfo local_receipt = message.recipientInfo( ID_LOCAL_USER );
    if( local_receipt.recipientId == ID_LOCAL_USER )
    {
      if( local_receipt.state == ReceiptState::Delivered || local_receipt.state == ReceiptState::Read )
        delivered_at_msecs = receiptMsecs( local_receipt.deliveryTimestamp, message.timestamp() );
      if( local_receipt.state == ReceiptState::Read )
        read_at_msecs = receiptMsecs( local_receipt.readTimestamp, message.timestamp() );
    }
  }

  DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
  if( !savepoint.isOpen() )
    return {};

  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO messages (message_uuid, group_id, sender_id, timestamp, delivered_at, read_at, starred, voice_played, payload, mentions_me, edited_at, deleted_at, change_shown_at, written_here, call_length_ms) "
    "VALUES (:message_uuid, :group_id, :sender_id, :timestamp, :delivered_at, :read_at, :starred, :voice_played, :payload, :mentions_me, :edited_at, :deleted_at, :change_shown_at, :written_here, :call_length_ms) "
    "ON CONFLICT(message_uuid) DO UPDATE SET "
    "  group_id = excluded.group_id, "
    "  sender_id = excluded.sender_id, "
    "  timestamp = excluded.timestamp, "
    "  delivered_at = excluded.delivered_at, "
    "  read_at = excluded.read_at, "
    "  starred = excluded.starred, "
    "  voice_played = excluded.voice_played, "
    "  payload = excluded.payload, "
    "  mentions_me = excluded.mentions_me, "
    "  edited_at = excluded.edited_at, "
    "  deleted_at = excluded.deleted_at, "
    "  change_shown_at = excluded.change_shown_at, "
    "  written_here = excluded.written_here, "
    // A save of an older copy never lowers a call's length written meanwhile.
    "  call_length_ms = COALESCE( MAX( call_length_ms, excluded.call_length_ms ), call_length_ms, excluded.call_length_ms ) "
    "RETURNING id;"
  );
  query.bindValue( ":message_uuid", message.messageUuid().toString( QUuid::WithoutBraces ) );
  query.bindValue( ":group_id", static_cast<qulonglong>( message.groupId() ) );
  query.bindValue( ":sender_id", static_cast<qulonglong>( message.senderId() ) );
  query.bindValue( ":timestamp", timestamp_msecs );
  query.bindValue( ":delivered_at", delivered_at_msecs );
  query.bindValue( ":read_at", read_at_msecs );
  query.bindValue( ":starred", message.isImportant() ? 1 : 0 );
  query.bindValue( ":voice_played", message.isVoicePlayed() ? 1 : 0 );
  query.bindValue( ":payload", encrypted_payload );
  query.bindValue( ":mentions_me", message.mentionsMe() ? 1 : 0 );
  query.bindValue( ":edited_at", message.editedAt().isValid() ? message.editedAt().toMSecsSinceEpoch() : qint64( 0 ) );
  query.bindValue( ":deleted_at", message.deletedAt().isValid() ? message.deletedAt().toMSecsSinceEpoch() : qint64( 0 ) );
  query.bindValue( ":change_shown_at", message.changeShownAt().isValid() ? message.changeShownAt().toMSecsSinceEpoch() : qint64( 0 ) );
  query.bindValue( ":written_here", message.isWrittenHere() ? 1 : 0 );
  query.bindValue( ":call_length_ms", message.callLengthMsecs() ? QVariant( *message.callLengthMsecs() ) : QVariant( QMetaType::fromType<qint64>() ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save message" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) )
               << "Error:" << query.lastError().text();
    return {};
  }

  if( !query.next() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain saved message" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) ) << "but RETURNING reported no row";
    return {};
  }

  const VNumber message_id = static_cast<VNumber>( query.value( 0 ).toULongLong() );
  query.finish(); // a statement still stepping would keep the savepoint from being released

  if( !saveChatMessageChildRows( db, message_id, message, queued_active_day ) )
    return {}; // the savepoint rolls the row back with them

  if( !savepoint.release() )
    return {};

  return ChatMessageSaveOutcome{ message_id, false };
}

bool DatabaseMain::saveChatMessageChildRows( QSqlDatabase& db, VNumber message_id, const ChatMessage& message, int queued_active_day )
{
  const QString message_uuid_text = message.messageUuid().toString( QUuid::WithoutBraces );

  if( message.senderId() == ID_LOCAL_USER )
  {
    const VNumberSet recipients = message.recipients();

    // A recipient no longer on the message (withdrawn, out of sight) loses its row.
    QStringList kept_ids;
    for( VNumber recipient_id : recipients )
      kept_ids.append( QString::number( recipient_id ) );
    QSqlQuery delete_query( db );
    delete_query.prepare( kept_ids.isEmpty()
      ? QStringLiteral( "DELETE FROM message_receipts WHERE message_id = :message_id;" )
      : QStringLiteral( "DELETE FROM message_receipts WHERE message_id = :message_id AND recipient_id NOT IN (%1);" ).arg( kept_ids.join( QLatin1Char( ',' ) ) ) );
    delete_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
    if( !delete_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to delete the withdrawn recipients of message" << qPrintable( message_uuid_text ) << ":" << delete_query.lastError().text();
      return false;
    }

    // **An existing pair keeps its waiting day, and its waiting flag while
    // its state is unchanged**: the waiting term's sweep may have stopped
    // waiting for it, and a later save of the same state must not start
    // the wait again. A pair that starts waiting again with a new state
    // (Failed, sent again) starts its day again: 0, stamped by the next sweep.
    QSqlQuery receipt_query( db );
    receipt_query.prepare(
      "INSERT INTO message_receipts (message_id, recipient_id, state, delivered_at, read_at, waiting, queued_active_day) "
      "VALUES (:message_id, :recipient_id, :state, :delivered_at, :read_at, :waiting, :queued_active_day) "
      "ON CONFLICT(message_id, recipient_id) DO UPDATE SET "
      "  queued_active_day = CASE WHEN excluded.state <> message_receipts.state AND message_receipts.waiting = 0 AND excluded.waiting = 1 "
      "                      THEN 0 ELSE message_receipts.queued_active_day END, "
      "  waiting = CASE WHEN excluded.state = message_receipts.state THEN message_receipts.waiting ELSE excluded.waiting END, "
      "  state = excluded.state, "
      "  delivered_at = excluded.delivered_at, "
      "  read_at = excluded.read_at;"
    );
    for( VNumber recipient_id : recipients )
    {
      const RecipientInfo info = message.recipientInfo( recipient_id );
      receipt_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
      receipt_query.bindValue( ":recipient_id", static_cast<qulonglong>( recipient_id ) );
      receipt_query.bindValue( ":state", static_cast<int>( info.state ) );
      receipt_query.bindValue( ":delivered_at", info.deliveryTimestamp.isValid() ? info.deliveryTimestamp.toMSecsSinceEpoch() : qint64( 0 ) );
      receipt_query.bindValue( ":read_at", info.readTimestamp.isValid() ? info.readTimestamp.toMSecsSinceEpoch() : qint64( 0 ) );
      receipt_query.bindValue( ":waiting", isReceiptWaiting( info.state, message.groupId() ) ? 1 : 0 );
      receipt_query.bindValue( ":queued_active_day", queued_active_day );
      if( !receipt_query.exec() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to save a recipient of message" << qPrintable( message_uuid_text ) << ":" << receipt_query.lastError().text();
        return false;
      }
    }
  }

  // Still a whole-message save: the reactions are written again as the
  // message holds them; the two owed-act tables keep each kept row's day.
  {
    QSqlQuery delete_query( db );
    delete_query.prepare( QStringLiteral( "DELETE FROM message_reactions WHERE message_id = :message_id;" ) );
    delete_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
    if( !delete_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to clear message_reactions of message" << qPrintable( message_uuid_text ) << ":" << delete_query.lastError().text();
      return false;
    }
  }

  const QHash<VNumber, ChatMessageReaction>& reactions = message.reactions();
  if( !reactions.isEmpty() )
  {
    QSqlQuery reaction_query( db );
    reaction_query.prepare( "INSERT INTO message_reactions (message_id, reactor_id, emoji, reacted_at, group_id) VALUES (:message_id, :reactor_id, :emoji, :reacted_at, :group_id);" );
    for( auto it = reactions.cbegin(); it != reactions.cend(); ++it )
    {
      reaction_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
      reaction_query.bindValue( ":group_id", static_cast<qulonglong>( message.groupId() ) );
      reaction_query.bindValue( ":reactor_id", static_cast<qulonglong>( it.key() ) );
      reaction_query.bindValue( ":emoji", it.value().emoji );
      reaction_query.bindValue( ":reacted_at", it.value().timestamp.isValid() ? it.value().timestamp.toMSecsSinceEpoch() : qint64( 0 ) );
      if( !reaction_query.exec() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to save a reaction to message" << qPrintable( message_uuid_text ) << ":" << reaction_query.lastError().text();
        return false;
      }
    }
  }

  // The removals first, then the local reaction's own recipients: a
  // recipient in both is owed the reaction, the latest of the two acts
  // (a local reaction exists only when it came after the removal).
  QHash<VNumber, bool> reaction_owed = owedTo( message.pendingReactionRemovalRecipientIds(), true );
  reaction_owed.insert( owedTo( message.reaction( ID_LOCAL_USER ).pendingRecipientIds, false ) );
  return writeOwedActRows( db, QStringLiteral( "message_reaction_outbox" ), message_id, reaction_owed, queued_active_day, false )
         && writeOwedActRows( db, QStringLiteral( "message_change_outbox" ), message_id, owedTo( message.pendingChangeRecipientIds(), false ), queued_active_day, false )
         && writeOwedActRows( db, QStringLiteral( "message_vote_outbox" ), message_id, owedTo( message.poll().vote( ID_LOCAL_USER ).pendingRecipientIds, false ), queued_active_day, false );
}

ChatMessageSaveOutcome DatabaseMain::saveChatMessage( const ChatMessage& message, int queued_active_day )
{
  if( updateDegradedTierAndCheck() )
  {
    enqueuePendingChatMessage( message );
    ChatMessageSaveOutcome deferred{ ID_INVALID, true };
    deferred.evictedFromHold = std::exchange( m_lastEvictedFromHold, {} );
    deferred.ownEvictedFromHold = std::exchange( m_lastOwnEvictedFromHold, false );
    return deferred;
  }

  // A copy held since the disk was full is the freshest one (every change
  // since patched it): it is what gets written, not this later save.
  const auto held_it = m_pendingChatMessages.constFind( message.messageUuid() );
  const ChatMessageSaveOutcome outcome = rawSaveChatMessage( held_it != m_pendingChatMessages.constEnd() ? held_it.value() : message, queued_active_day );

  // A previously-deferred copy of this same message (e.g. it was queued
  // while degraded, then space recovered before the periodic sweep ran)
  // is now genuinely durable -- drop it from the pending queue rather than
  // retrying it again on the next sweep.
  if( outcome.assignedId != ID_INVALID )
  {
    const QUuid uuid = message.messageUuid();
    if( m_pendingChatMessages.remove( uuid ) )
      m_pendingChatMessageOrder.removeOne( uuid );
  }

  return outcome;
}

ChatMessageSaveOutcome DatabaseMain::saveChatMessageIfAbsent( const ChatMessage& message )
{
  // A copy still waiting in the low-disk-space queue counts as "already
  // here" too: it is the richer local copy (or at least the same one), and
  // a retry must not replace it either.
  const auto pending = m_pendingChatMessages.constFind( message.messageUuid() );
  if( pending != m_pendingChatMessages.cend() )
    return ChatMessageSaveOutcome{ ID_INVALID, true, true, pending->senderId(), pending->groupId() };

  QSqlDatabase db = m_connection.database();
  if( db.isOpen() )
  {
    QSqlQuery query( db );
    query.prepare( "SELECT id, sender_id, group_id FROM messages WHERE message_uuid = :message_uuid LIMIT 1;" );
    query.bindValue( ":message_uuid", message.messageUuid().toString( QUuid::WithoutBraces ) );
    if( !query.exec() )
      qCWarning( lcDatabase ) << "DatabaseMain could not look for message" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) )
                              << "before inserting it:" << query.lastError().text();
    else if( query.next() )
      return ChatMessageSaveOutcome{ query.value( 0 ).toULongLong(), false, true, query.value( 1 ).toULongLong(), query.value( 2 ).toULongLong() };
  }

  if( message.senderId() != ID_LOCAL_USER && wasDeletedHere( message.messageUuid(), { storedUserUuid( message.senderId() ) } ) )
  {
    ChatMessageSaveOutcome outcome;
    outcome.deletedHere = true;
    return outcome;
  }

  return saveChatMessage( message );
}

QList<ChatMessage> DatabaseMain::readChatMessages( QSqlQuery& query, const char* what ) const
{
  QList<ChatMessage> result_list;
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load" << what << "Error:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 9 ).toByteArray(),
                                                         DatabaseSealContext::forMessage( QUuid( query.value( 1 ).toString() ), static_cast<VNumber>( query.value( 2 ).toULongLong() ),
                                                                             static_cast<VNumber>( query.value( 3 ).toULongLong() ), query.value( 4 ).toLongLong() ) );
    if( !json_doc.isObject() )
      continue;

    ChatMessage message;
    message.fromJsonObject( json_doc.object() );
    message.setId( static_cast<VNumber>( query.value( 0 ).toULongLong() ) );
    message.setMessageUuid( QUuid( query.value( 1 ).toString() ) );
    message.setGroupId( static_cast<VNumber>( query.value( 2 ).toULongLong() ) );
    message.setSenderId( static_cast<VNumber>( query.value( 3 ).toULongLong() ) );
    message.setTimestamp( QDateTime::fromMSecsSinceEpoch( query.value( 4 ).toLongLong(), QTimeZone::UTC ) );
    message.setImportant( query.value( 7 ).toInt() != 0 );
    message.setVoicePlayed( query.value( 8 ).toInt() != 0 );
    message.setMentionsMe( query.value( 10 ).toInt() != 0 );
    if( query.value( 11 ).toLongLong() != 0 )
      message.setEditedAt( QDateTime::fromMSecsSinceEpoch( query.value( 11 ).toLongLong(), QTimeZone::UTC ) );
    if( query.value( 12 ).toLongLong() != 0 )
      message.setDeletedAt( QDateTime::fromMSecsSinceEpoch( query.value( 12 ).toLongLong(), QTimeZone::UTC ) );
    if( query.value( 13 ).toLongLong() != 0 )
      message.setChangeShownAt( QDateTime::fromMSecsSinceEpoch( query.value( 13 ).toLongLong(), QTimeZone::UTC ) );
    if( !query.value( 14 ).isNull() )
      message.setCallLengthMsecs( query.value( 14 ).toLongLong() );

    // A received message's own receipt, from its two columns: none at all
    // until it was delivered here (its first save precedes the receipt).
    const qint64 delivered_at_msecs = query.value( 5 ).toLongLong();
    const qint64 read_at_msecs = query.value( 6 ).toLongLong();
    if( message.senderId() != ID_LOCAL_USER && ( delivered_at_msecs != 0 || read_at_msecs != 0 ) )
    {
      RecipientInfo local_receipt;
      local_receipt.recipientId = ID_LOCAL_USER;
      local_receipt.state = read_at_msecs != 0 ? ReceiptState::Read : ReceiptState::Delivered;
      local_receipt.deliveryTimestamp = QDateTime::fromMSecsSinceEpoch( delivered_at_msecs != 0 ? delivered_at_msecs : read_at_msecs, QTimeZone::UTC );
      if( read_at_msecs != 0 )
        local_receipt.readTimestamp = QDateTime::fromMSecsSinceEpoch( read_at_msecs, QTimeZone::UTC );
      message.restoreRecipientInfo( local_receipt );
    }

    result_list.append( message );
  }
  query.finish();

  attachChildRows( result_list );
  return result_list;
}

void DatabaseMain::attachChildRows( QList<ChatMessage>& messages ) const
{
  if( messages.isEmpty() )
    return;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return;

  QHash<VNumber, qsizetype> index_by_id;
  for( qsizetype i = 0; i < messages.size(); ++i )
    index_by_id.insert( messages.at( i ).id(), i );

  // Integers read from the database itself, so written into the statement:
  // no placeholder limit to chunk around.
  const QList<VNumber> ids = index_by_id.keys();
  QStringList id_texts;
  id_texts.reserve( ids.size() );
  for( VNumber id : ids )
    id_texts.append( QString::number( id ) );
  const QString id_list = id_texts.join( QLatin1Char( ',' ) );

  QSqlQuery receipt_query( db );
  if( receipt_query.exec( QStringLiteral( "SELECT message_id, recipient_id, state, delivered_at, read_at FROM message_receipts WHERE message_id IN (%1);" ).arg( id_list ) ) )
  {
    while( receipt_query.next() )
    {
      ChatMessage& message = messages[ index_by_id.value( static_cast<VNumber>( receipt_query.value( 0 ).toULongLong() ) ) ];
      RecipientInfo info;
      info.recipientId = static_cast<VNumber>( receipt_query.value( 1 ).toULongLong() );
      // Range-checked against a corrupted or newer row: Pending, the
      // neutral "not yet confirmed" a recipient with no receipt has.
      const int raw_state = receipt_query.value( 2 ).toInt();
      info.state = raw_state >= 0 && raw_state < static_cast<int>( ReceiptState::NumReceiptStates ) ? static_cast<ReceiptState>( raw_state ) : ReceiptState::Pending;
      const qint64 delivered_at_msecs = receipt_query.value( 3 ).toLongLong();
      const qint64 read_at_msecs = receipt_query.value( 4 ).toLongLong();
      if( delivered_at_msecs != 0 )
        info.deliveryTimestamp = QDateTime::fromMSecsSinceEpoch( delivered_at_msecs, QTimeZone::UTC );
      if( read_at_msecs != 0 )
        info.readTimestamp = QDateTime::fromMSecsSinceEpoch( read_at_msecs, QTimeZone::UTC );
      message.restoreRecipientInfo( info );
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the recipients of" << messages.size() << "message(s):" << receipt_query.lastError().text();
  }

  QSqlQuery reaction_query( db );
  if( reaction_query.exec( QStringLiteral( "SELECT message_id, reactor_id, emoji, reacted_at FROM message_reactions WHERE message_id IN (%1);" ).arg( id_list ) ) )
  {
    while( reaction_query.next() )
    {
      ChatMessage& message = messages[ index_by_id.value( static_cast<VNumber>( reaction_query.value( 0 ).toULongLong() ) ) ];
      const QString emoji = reaction_query.value( 2 ).toString();
      if( !ChatMessageReaction::isValidEmoji( emoji ) )
        continue; // a corrupted row is skipped, never the whole message
      message.setReaction( static_cast<VNumber>( reaction_query.value( 1 ).toULongLong() ), emoji,
                           QDateTime::fromMSecsSinceEpoch( reaction_query.value( 3 ).toLongLong(), QTimeZone::UTC ) );
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the reactions of" << messages.size() << "message(s):" << reaction_query.lastError().text();
  }

  QSqlQuery outbox_query( db );
  if( outbox_query.exec( QStringLiteral( "SELECT message_id, recipient_id, is_removal FROM message_reaction_outbox WHERE message_id IN (%1);" ).arg( id_list ) ) )
  {
    QHash<VNumber, VNumberSet> pending_by_id;
    QHash<VNumber, VNumberSet> pending_removal_by_id;
    while( outbox_query.next() )
    {
      const VNumber message_id = static_cast<VNumber>( outbox_query.value( 0 ).toULongLong() );
      const VNumber recipient_id = static_cast<VNumber>( outbox_query.value( 1 ).toULongLong() );
      if( outbox_query.value( 2 ).toInt() != 0 )
        pending_removal_by_id[ message_id ].add( recipient_id );
      else
        pending_by_id[ message_id ].add( recipient_id );
    }

    for( auto it = pending_by_id.cbegin(); it != pending_by_id.cend(); ++it )
    {
      // Owed only while the local reaction exists: setReactionPendingRecipients() refuses otherwise.
      static_cast<void>( messages[ index_by_id.value( it.key() ) ].setReactionPendingRecipients( ID_LOCAL_USER, it.value() ) );
    }
    for( auto it = pending_removal_by_id.cbegin(); it != pending_removal_by_id.cend(); ++it )
      messages[ index_by_id.value( it.key() ) ].setPendingReactionRemovalRecipientIds( it.value() );
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the reaction outbox of" << messages.size() << "message(s):" << outbox_query.lastError().text();
  }

  QSqlQuery change_query( db );
  if( change_query.exec( QStringLiteral( "SELECT message_id, recipient_id FROM message_change_outbox WHERE message_id IN (%1);" ).arg( id_list ) ) )
  {
    QHash<VNumber, VNumberSet> owed_by_id;
    while( change_query.next() )
      owed_by_id[ static_cast<VNumber>( change_query.value( 0 ).toULongLong() ) ].add( static_cast<VNumber>( change_query.value( 1 ).toULongLong() ) );
    for( auto it = owed_by_id.cbegin(); it != owed_by_id.cend(); ++it )
      messages[ index_by_id.value( it.key() ) ].setPendingChangeRecipientIds( it.value() );
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the change outbox of" << messages.size() << "message(s):" << change_query.lastError().text();
  }

  QSqlQuery vote_query( db );
  if( vote_query.exec( QStringLiteral( "SELECT message_id, recipient_id FROM message_vote_outbox WHERE message_id IN (%1);" ).arg( id_list ) ) )
  {
    QHash<VNumber, VNumberSet> owed_by_id;
    while( vote_query.next() )
      owed_by_id[ static_cast<VNumber>( vote_query.value( 0 ).toULongLong() ) ].add( static_cast<VNumber>( vote_query.value( 1 ).toULongLong() ) );
    for( auto it = owed_by_id.cbegin(); it != owed_by_id.cend(); ++it )
    {
      // Owed only while the local vote exists: setVotePendingRecipients() refuses otherwise.
      ChatMessage& message = messages[ index_by_id.value( it.key() ) ];
      ChatPoll poll = message.poll();
      if( poll.setVotePendingRecipients( ID_LOCAL_USER, it.value() ) )
        message.setPoll( poll );
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the vote outbox of" << messages.size() << "message(s):" << vote_query.lastError().text();
  }
}

qint64 DatabaseMain::countChatMessagesBetween( VNumber group_id, VNumber before_message_id, const QUuid& message_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || message_uuid.isNull() )
    return -1;

  QSqlQuery target_query( db );
  target_query.prepare( "SELECT timestamp, id FROM messages WHERE message_uuid = :message_uuid AND group_id = :group_id;" );
  target_query.bindValue( ":message_uuid", message_uuid.toString( QUuid::WithoutBraces ) );
  target_query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
  if( !target_query.exec() || !target_query.next() )
    return -1;
  const qint64 target_timestamp = target_query.value( 0 ).toLongLong();
  const qulonglong target_id = target_query.value( 1 ).toULongLong();
  target_query.finish();

  QSqlQuery count_query( db );
  if( before_message_id == ID_INVALID )
  {
    count_query.prepare( "SELECT COUNT(*) FROM messages WHERE group_id = :group_id AND (timestamp, id) >= (:target_timestamp, :target_id);" );
  }
  else
  {
    QSqlQuery cursor_query( db );
    cursor_query.prepare( "SELECT timestamp FROM messages WHERE id = :id AND group_id = :group_id;" );
    cursor_query.bindValue( ":id", static_cast<qulonglong>( before_message_id ) );
    cursor_query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
    if( !cursor_query.exec() || !cursor_query.next() )
      return -1;
    const qint64 cursor_timestamp = cursor_query.value( 0 ).toLongLong();
    if( std::make_pair( target_timestamp, target_id ) >= std::make_pair( cursor_timestamp, static_cast<qulonglong>( before_message_id ) ) )
      return -1;

    count_query.prepare( "SELECT COUNT(*) FROM messages WHERE group_id = :group_id AND (timestamp, id) >= (:target_timestamp, :target_id) "
                         "AND (timestamp, id) < (:cursor_timestamp, :cursor_id);" );
    count_query.bindValue( ":cursor_timestamp", cursor_timestamp );
    count_query.bindValue( ":cursor_id", static_cast<qulonglong>( before_message_id ) );
  }
  count_query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
  count_query.bindValue( ":target_timestamp", target_timestamp );
  count_query.bindValue( ":target_id", target_id );
  if( !count_query.exec() || !count_query.next() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain could not count the rows of chat" << group_id << "down to message"
                            << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << ":" << count_query.lastError().text();
    return -1;
  }
  return count_query.value( 0 ).toLongLong();
}

QList<ChatMessage> DatabaseMain::loadChatMessages( VNumber group_id, VNumber before_message_id, int limit )
{
  QList<ChatMessage> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load messages on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( before_message_id == ID_INVALID )
  {
    query.prepare( QStringLiteral( "SELECT %1 FROM messages WHERE group_id = :group_id "
                                   "ORDER BY timestamp DESC, id DESC LIMIT :limit;" ).arg( messageColumns() ) );
    query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
    query.bindValue( ":limit", limit );
  }
  else
  {
    // The cursor's own place in the conversation's order: its time, then its id.
    QSqlQuery cursor_query( db );
    cursor_query.prepare( "SELECT timestamp FROM messages WHERE id = :id AND group_id = :group_id;" );
    cursor_query.bindValue( ":id", static_cast<qulonglong>( before_message_id ) );
    cursor_query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
    if( !cursor_query.exec() || !cursor_query.next() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain cannot page chat" << group_id << "before message id" << before_message_id << "-- not a message of that chat";
      return result_list;
    }
    const qint64 cursor_timestamp = cursor_query.value( 0 ).toLongLong();

    // A row value: the page index serves it as one range, not a scan from the newest row.
    query.prepare( QStringLiteral( "SELECT %1 FROM messages WHERE group_id = :group_id AND (timestamp, id) < (:timestamp, :id) "
                                   "ORDER BY timestamp DESC, id DESC LIMIT :limit;" ).arg( messageColumns() ) );
    query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
    query.bindValue( ":timestamp", cursor_timestamp );
    query.bindValue( ":id", static_cast<qulonglong>( before_message_id ) );
    query.bindValue( ":limit", limit );
  }

  result_list = readChatMessages( query, "a page of messages" );
  std::reverse( result_list.begin(), result_list.end() ); // chronological order

  // Only the newest page (never an older one being scrolled back into) can
  // ever need this: a pending, not-yet-saved message is by construction
  // the newest thing in its chat.
  if( before_message_id == ID_INVALID )
  {
    // In the order they were held (they have no id yet): of equal stamps the later is the newer, every run alike.
    QList<ChatMessage> pending_for_group;
    for( const QUuid& held_uuid : std::as_const( m_pendingChatMessageOrder ) )
    {
      const auto held_it = m_pendingChatMessages.constFind( held_uuid );
      if( held_it != m_pendingChatMessages.cend() && held_it.value().groupId() == group_id )
        pending_for_group.append( held_it.value() );
    }

    if( !pending_for_group.isEmpty() )
    {
      result_list.append( pending_for_group );
      std::stable_sort( result_list.begin(), result_list.end(),
        []( const ChatMessage& a, const ChatMessage& b ) { return a.timestamp() < b.timestamp(); } );

      // Trim from the OLD end, never evicting a pending item to keep an
      // older real row -- pending items are exactly what this merge exists
      // to keep visible, and (being the newest) already sort to the end.
      if( result_list.size() > limit )
        result_list = result_list.mid( result_list.size() - limit );
    }
  }

  return result_list;
}

int DatabaseMain::maxHeldOperations() noexcept
{
  return c_maxHeldOperations;
}

QList<ChatMessageReadMark> DatabaseMain::readUnreadMarks( const QList<QUuid>& message_uuids ) const
{
  QList<ChatMessageReadMark> marks;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || message_uuids.isEmpty() )
    return marks;

  for( qsizetype first = 0; first < message_uuids.size(); first += c_maxBoundValuesPerStatement )
  {
    const QList<QUuid> chunk = message_uuids.mid( first, c_maxBoundValuesPerStatement );
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "SELECT message_uuid, sender_id, group_id, mentions_me, written_here FROM messages WHERE message_uuid IN (%1) AND %2;" )
                     .arg( placeholders( chunk.size() ), unreadCondition() ) );
    for( const QUuid& message_uuid : chunk )
      query.addBindValue( message_uuid.toString( QUuid::WithoutBraces ) );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read which messages are unread:" << query.lastError().text();
      continue;
    }
    while( query.next() )
      marks.append( ChatMessageReadMark{ QUuid( query.value( 0 ).toString() ), static_cast<VNumber>( query.value( 1 ).toULongLong() ),
                                         static_cast<VNumber>( query.value( 2 ).toULongLong() ), query.value( 3 ).toInt() != 0, query.value( 4 ).toInt() != 0 } );
  }
  return marks;
}

QList<ChatMessageReadMark> DatabaseMain::markChatRead( VNumber group_id, const QDateTime& at )
{
  QList<ChatMessageReadMark> marks;
  QList<QUuid> stored_uuids;

  QSqlDatabase db = m_connection.database();
  if( db.isOpen() )
  {
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "SELECT message_uuid, sender_id, mentions_me, written_here FROM messages INDEXED BY idx_messages_unread WHERE group_id = :group_id AND %1 "
                                   "ORDER BY timestamp ASC, id ASC;" ).arg( unreadCondition() ) );
    query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
    if( query.exec() )
    {
      while( query.next() )
      {
        const QUuid message_uuid( query.value( 0 ).toString() );
        stored_uuids.append( message_uuid );
        marks.append( ChatMessageReadMark{ message_uuid, static_cast<VNumber>( query.value( 1 ).toULongLong() ), group_id, query.value( 2 ).toInt() != 0, query.value( 3 ).toInt() != 0 } );
      }
    }
    else
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read the unread messages of chat" << group_id << ":" << query.lastError().text();
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot mark a chat read on closed database -- marking only still-pending in-memory messages";
  }

  // Held for lack of disk space: marked in place, answered with the others.
  for( const QUuid& message_uuid : std::as_const( m_pendingChatMessageOrder ) )
  {
    ChatMessage& held = m_pendingChatMessages[ message_uuid ];
    if( held.groupId() != group_id || held.senderId() == ID_LOCAL_USER || held.recipientState( ID_LOCAL_USER ) == ReceiptState::Read )
      continue;
    held.addRecipient( ID_LOCAL_USER );
    held.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, std::max( at, held.timestamp() ) );
    marks.append( ChatMessageReadMark{ message_uuid, held.senderId(), group_id, held.mentionsMe(), held.isWrittenHere() } );
  }

  // Named by the messages it answered, never "the chat": while it waits
  // for the disk, one arriving meanwhile must stay unread.
  if( !stored_uuids.isEmpty() )
  {
    DatabaseHeldOperation operation;
    operation.kind = DatabaseHeldOperation::Kind::MarkMessagesRead;
    operation.messageUuids = stored_uuids;
    operation.at = at;
    runOperation( operation );
  }

  return marks;
}

QList<ChatMessageReadMark> DatabaseMain::markMessagesRead( const QList<QUuid>& message_uuids, const QDateTime& at )
{
  QList<ChatMessageReadMark> marks;
  QList<QUuid> stored_uuids;
  for( const QUuid& message_uuid : message_uuids )
  {
    auto held_it = m_pendingChatMessages.find( message_uuid );
    if( held_it == m_pendingChatMessages.end() )
    {
      stored_uuids.append( message_uuid );
      continue;
    }
    ChatMessage& held = held_it.value();
    if( held.senderId() == ID_LOCAL_USER || held.recipientState( ID_LOCAL_USER ) == ReceiptState::Read )
      continue;
    held.addRecipient( ID_LOCAL_USER );
    held.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, std::max( at, held.timestamp() ) );
    marks.append( ChatMessageReadMark{ message_uuid, held.senderId(), held.groupId(), held.mentionsMe(), held.isWrittenHere() } );
  }

  const QList<ChatMessageReadMark> stored_marks = readUnreadMarks( stored_uuids );
  if( !stored_marks.isEmpty() )
  {
    DatabaseHeldOperation operation;
    operation.kind = DatabaseHeldOperation::Kind::MarkMessagesRead;
    for( const ChatMessageReadMark& mark : stored_marks )
      operation.messageUuids.append( mark.messageUuid );
    operation.at = at;
    runOperation( operation );
  }

  marks.append( stored_marks );
  return marks;
}

bool DatabaseMain::setReceiptState( const QUuid& message_uuid, VNumber group_id, VNumber recipient_id, ReceiptState state, const QDateTime& at )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetReceiptState;
  operation.messageUuids = { message_uuid };
  operation.groupId = group_id;
  operation.recipientId = recipient_id;
  operation.state = state;
  operation.at = at;
  return runOperation( operation );
}

QList<ChatMessageReceiptUpdate> DatabaseMain::summariesOf( const QList<std::pair<QUuid, VNumber>>& changed ) const
{
  QList<ChatMessageReceiptUpdate> updates;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return updates;

  // Every recipient's row of one message, by its key: its standing, no payload.
  QSqlQuery query( db );
  query.prepare( "SELECT messages.group_id, message_receipts.recipient_id, message_receipts.state FROM messages "
                 "JOIN message_receipts ON message_receipts.message_id = messages.id WHERE messages.message_uuid = :message_uuid;" );
  for( const auto& [ message_uuid, recipient_id ] : changed )
  {
    query.bindValue( ":message_uuid", message_uuid.toString( QUuid::WithoutBraces ) );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read the recipients of message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) ) << ":" << query.lastError().text();
      continue;
    }

    ChatMessage standing;
    VNumber group_id = ID_INVALID;
    while( query.next() )
    {
      group_id = static_cast<VNumber>( query.value( 0 ).toULongLong() );
      RecipientInfo info;
      info.recipientId = static_cast<VNumber>( query.value( 1 ).toULongLong() );
      const int raw_state = query.value( 2 ).toInt();
      info.state = raw_state >= 0 && raw_state < static_cast<int>( ReceiptState::NumReceiptStates ) ? static_cast<ReceiptState>( raw_state ) : ReceiptState::Pending;
      standing.restoreRecipientInfo( info );
    }
    query.finish();

    // A held message's copies are in memory, not in the table.
    const auto held_it = m_pendingChatMessages.constFind( message_uuid );
    if( held_it != m_pendingChatMessages.constEnd() )
    {
      standing = held_it.value();
      group_id = standing.groupId();
    }

    updates.append( ChatMessageReceiptUpdate{ message_uuid, group_id, recipient_id, ChatMessageReceiptSummary::of( standing ) } );
  }
  return updates;
}

QList<ChatMessageReceiptUpdate> DatabaseMain::expireWaitingCopies( int today_active_day, int term_active_days )
{
  QList<ChatMessageReceiptUpdate> expired;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || today_active_day <= 0 )
    return expired;

  const bool writes_held = updateDegradedTierAndCheck();

  // A pair that never had its day (saved while the disk was full, or by a
  // caller that had none) begins waiting today.
  if( !writes_held )
  {
    QSqlQuery stamp_query( db );
    stamp_query.prepare( "UPDATE message_receipts INDEXED BY idx_message_receipts_waiting SET queued_active_day = :today "
                         "WHERE waiting = 1 AND queued_active_day = 0;" );
    stamp_query.bindValue( ":today", today_active_day );
    if( !stamp_query.exec() )
      qCWarning( lcDatabase ) << "DatabaseMain failed to stamp the waiting copies with today:" << stamp_query.lastError().text();
  }

  if( term_active_days <= 0 )
    return expired; // 0: a copy waits for ever

  const int last_day_still_waiting = today_active_day - term_active_days;
  const QString in_flight = QStringLiteral( "(%1, %2)" ).arg( static_cast<int>( ReceiptState::Pending ) ).arg( static_cast<int>( ReceiptState::Sent ) );

  // What it answers is read first: the undelivered copies past the term.
  QList<std::pair<QUuid, VNumber>> failed_pairs;
  {
    QSqlQuery select_query( db );
    select_query.prepare( QStringLiteral( "SELECT messages.message_uuid, message_receipts.recipient_id FROM message_receipts INDEXED BY idx_message_receipts_waiting "
                                          "CROSS JOIN messages ON messages.id = message_receipts.message_id "
                                          "WHERE message_receipts.waiting = 1 AND message_receipts.state IN %1 "
                                          "AND message_receipts.queued_active_day <> 0 AND message_receipts.queued_active_day <= :last_day "
                                          "ORDER BY messages.timestamp ASC, messages.id ASC;" ).arg( in_flight ) );
    select_query.bindValue( ":last_day", last_day_still_waiting );
    if( !select_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read the copies past their waiting term:" << select_query.lastError().text();
      return expired;
    }
    while( select_query.next() )
      failed_pairs.append( { QUuid( select_query.value( 0 ).toString() ), static_cast<VNumber>( select_query.value( 1 ).toULongLong() ) } );
  }

  if( writes_held )
  {
    // Held, in order, like any change to a stored message; a Delivered
    // copy stops being waited for at the next sweep that can write.
    for( const auto& [ message_uuid, recipient_id ] : failed_pairs )
    {
      DatabaseHeldOperation operation;
      operation.kind = DatabaseHeldOperation::Kind::SetReceiptState;
      operation.messageUuids = { message_uuid };
      operation.recipientId = recipient_id;
      operation.state = ReceiptState::Failed;
      operation.at = QDateTime::currentDateTimeUtc();
      runOperation( operation );
    }
  }
  else
  {
    DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
    if( !savepoint.isOpen() )
      return expired;

    QSqlQuery fail_query( db );
    fail_query.prepare( QStringLiteral( "UPDATE message_receipts INDEXED BY idx_message_receipts_waiting SET state = %1, waiting = 0 "
                                        "WHERE waiting = 1 AND state IN %2 AND queued_active_day <> 0 AND queued_active_day <= :last_day;" )
                          .arg( static_cast<int>( ReceiptState::Failed ) ).arg( in_flight ) );
    fail_query.bindValue( ":last_day", last_day_still_waiting );

    // A Delivered copy keeps its state, it only stops being waited for: its
    // read may still come, applied by a named read acknowledgment.
    QSqlQuery stop_query( db );
    stop_query.prepare( QStringLiteral( "UPDATE message_receipts INDEXED BY idx_message_receipts_waiting SET waiting = 0 "
                                        "WHERE waiting = 1 AND state = %1 AND queued_active_day <> 0 AND queued_active_day <= :last_day;" )
                          .arg( static_cast<int>( ReceiptState::Delivered ) ) );
    stop_query.bindValue( ":last_day", last_day_still_waiting );

    if( !fail_query.exec() || !stop_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to end the copies past their waiting term:" << fail_query.lastError().text() << stop_query.lastError().text();
      return expired;
    }
    if( !savepoint.release() )
      return expired;
  }

  expired = summariesOf( failed_pairs );
  if( !expired.isEmpty() )
    qCDebug( lcDatabase ) << "DatabaseMain gave up" << expired.size() << "copy(ies) undelivered for" << term_active_days << "active day(s)";
  return expired;
}

QList<GivenUpOwedAct> DatabaseMain::expireOwedActs( int today_active_day, int term_active_days )
{
  QList<GivenUpOwedAct> given_up;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || today_active_day <= 0 || updateDegradedTierAndCheck() )
    return given_up; // while writes are held, the next sweep that can write does it

  DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
  if( !savepoint.isOpen() )
    return given_up;

  for( const QString& table : c_owedActTables )
  {
    // A row that never had its day (saved while the disk was full, or
    // before the day existed) begins waiting today.
    QSqlQuery stamp_query( db );
    stamp_query.prepare( QStringLiteral( "UPDATE %1 SET queued_active_day = :today WHERE queued_active_day = 0;" ).arg( table ) );
    stamp_query.bindValue( ":today", today_active_day );
    if( !stamp_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to stamp" << qPrintable( table ) << "with today:" << stamp_query.lastError().text();
      return {};
    }
    if( term_active_days <= 0 )
      continue; // 0: an act stays owed for ever

    QSqlQuery select_query( db );
    select_query.prepare( QStringLiteral( "SELECT messages.message_uuid, %1.recipient_id FROM %1 CROSS JOIN messages ON messages.id = %1.message_id "
                                          "WHERE %1.queued_active_day <= :last_day;" ).arg( table ) );
    select_query.bindValue( ":last_day", today_active_day - term_active_days );
    if( !select_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read" << qPrintable( table ) << "past its term:" << select_query.lastError().text();
      return {};
    }
    const GivenUpOwedAct::Act act = table == QLatin1String( "message_reaction_outbox" ) ? GivenUpOwedAct::Act::Reaction
                                    : table == QLatin1String( "message_vote_outbox" ) ? GivenUpOwedAct::Act::Vote : GivenUpOwedAct::Act::Change;
    while( select_query.next() )
      given_up.append( GivenUpOwedAct{ QUuid( select_query.value( 0 ).toString() ), static_cast<VNumber>( select_query.value( 1 ).toULongLong() ), act } );
    select_query.finish();

    QSqlQuery delete_query( db );
    delete_query.prepare( QStringLiteral( "DELETE FROM %1 WHERE queued_active_day <= :last_day;" ).arg( table ) );
    delete_query.bindValue( ":last_day", today_active_day - term_active_days );
    if( !delete_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to give up" << qPrintable( table ) << "past its term:" << delete_query.lastError().text();
      return {};
    }
  }

  if( !savepoint.release() )
    return {};
  if( !given_up.isEmpty() )
    qCDebug( lcDatabase ) << "DatabaseMain gave up" << given_up.size() << "owed reaction(s), change(s) or vote(s), owed for" << term_active_days << "active day(s)";
  return given_up;
}

QList<ChatMessageReceiptUpdate> DatabaseMain::markReadBy( VNumber group_id, VNumber recipient_id, const QList<QUuid>& message_uuids, const QDateTime& at )
{
  QList<QUuid> changed;

  // Held own messages first: changed in place.
  for( const QUuid& message_uuid : std::as_const( m_pendingChatMessageOrder ) )
  {
    ChatMessage& held = m_pendingChatMessages[ message_uuid ];
    if( held.groupId() != group_id || held.senderId() != ID_LOCAL_USER || !held.recipients().contains( recipient_id ) )
      continue;
    if( !message_uuids.isEmpty() && !message_uuids.contains( message_uuid ) )
      continue;
    const ReceiptState state = held.recipientState( recipient_id );
    if( state == ReceiptState::Read || state == ReceiptState::Failed )
      continue;
    held.updateRecipientState( recipient_id, ReceiptState::Read, std::max( at, held.timestamp() ) );
    changed.append( message_uuid );
  }

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot apply a read acknowledgment on closed database";
    return {};
  }

  // What changes is read first, then written (by the uuids it found).
  QList<QUuid> stored_uuids;
  // The chat and the recipient are numbers of ours, written into the text:
  // a statement binding by position (the uuids) cannot also bind by name.
  const auto read_candidates = [ &stored_uuids ]( QSqlQuery& query )
  {
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read the messages a read acknowledgment applies to:" << query.lastError().text();
      return;
    }
    while( query.next() )
      stored_uuids.append( QUuid( query.value( 0 ).toString() ) );
  };

  const QString still_unread_states = QStringLiteral( "(%1, %2, %3)" )
                                        .arg( static_cast<int>( ReceiptState::Pending ) )
                                        .arg( static_cast<int>( ReceiptState::Sent ) )
                                        .arg( static_cast<int>( ReceiptState::Delivered ) );
  if( message_uuids.isEmpty() )
  {
    // "Every one": the pairs still in flight, through their own index.
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "SELECT messages.message_uuid FROM message_receipts INDEXED BY idx_message_receipts_waiting "
                                   "CROSS JOIN messages ON messages.id = message_receipts.message_id "
                                   "WHERE message_receipts.recipient_id = %1 AND message_receipts.waiting = 1 "
                                   "AND message_receipts.state IN %2 AND messages.group_id = %3;" )
                     .arg( recipient_id ).arg( still_unread_states ).arg( group_id ) );
    read_candidates( query );
  }
  else
  {
    for( qsizetype first = 0; first < message_uuids.size(); first += c_maxBoundValuesPerStatement )
    {
      const QList<QUuid> chunk = message_uuids.mid( first, c_maxBoundValuesPerStatement );
      QSqlQuery query( db );
      query.prepare( QStringLiteral( "SELECT messages.message_uuid FROM messages JOIN message_receipts ON message_receipts.message_id = messages.id "
                                     "WHERE messages.message_uuid IN (%1) AND messages.sender_id = %2 AND messages.group_id = %3 "
                                     "AND message_receipts.recipient_id = %4 AND message_receipts.state IN %5;" )
                       .arg( placeholders( chunk.size() ) ).arg( ID_LOCAL_USER ).arg( group_id ).arg( recipient_id ).arg( still_unread_states ) );
      for( const QUuid& message_uuid : chunk )
        query.addBindValue( message_uuid.toString( QUuid::WithoutBraces ) );
      read_candidates( query );
    }
  }

  if( !stored_uuids.isEmpty() )
  {
    DatabaseHeldOperation operation;
    operation.kind = DatabaseHeldOperation::Kind::MarkReadBy;
    operation.messageUuids = stored_uuids;
    operation.groupId = group_id;
    operation.recipientId = recipient_id;
    operation.at = at;
    runOperation( operation );
  }

  changed.append( stored_uuids );

  QList<std::pair<QUuid, VNumber>> changed_pairs;
  for( const QUuid& message_uuid : std::as_const( changed ) )
    changed_pairs.append( { message_uuid, recipient_id } );
  return summariesOf( changed_pairs );
}

bool DatabaseMain::withdrawRecipients( const QUuid& message_uuid, const VNumberSet& recipient_ids )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::WithdrawRecipients;
  operation.messageUuids = { message_uuid };
  operation.recipientIds = recipient_ids;
  return runOperation( operation );
}

bool DatabaseMain::setReaction( const QUuid& message_uuid, VNumber reactor_id, const QString& emoji, const QDateTime& at )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetReaction;
  operation.messageUuids = { message_uuid };
  operation.recipientId = reactor_id;
  operation.emoji = emoji;
  operation.at = at;
  return runOperation( operation );
}

bool DatabaseMain::removeReaction( const QUuid& message_uuid, VNumber reactor_id )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::RemoveReaction;
  operation.messageUuids = { message_uuid };
  operation.recipientId = reactor_id;
  return runOperation( operation );
}

bool DatabaseMain::setReactionPending( const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, int active_day, bool starts_waiting )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetReactionPending;
  operation.messageUuids = { message_uuid };
  operation.recipientIds = recipient_ids;
  operation.flag = is_removal;
  operation.activeDay = active_day;
  operation.startsWaiting = starts_waiting;
  return runOperation( operation );
}

bool DatabaseMain::setStarred( const QUuid& message_uuid, bool starred )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetStarred;
  operation.messageUuids = { message_uuid };
  operation.flag = starred;
  return runOperation( operation );
}

bool DatabaseMain::setVoicePlayed( const QUuid& message_uuid )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetVoicePlayed;
  operation.messageUuids = { message_uuid };
  return runOperation( operation );
}

bool DatabaseMain::setConvertedVoice( const QUuid& message_uuid, const ChatMessageAttachment& converted )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetConvertedVoice;
  operation.messageUuids = { message_uuid };
  operation.attachment = converted;
  return runOperation( operation );
}

bool DatabaseMain::setCallLength( const QUuid& message_uuid, qint64 msecs )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetCallLength;
  operation.messageUuids = { message_uuid };
  operation.lengthMsecs = msecs;
  return runOperation( operation );
}

bool DatabaseMain::editMessageText( const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::EditMessageText;
  operation.messageUuids = { message_uuid };
  operation.text = text;
  operation.mentions = mentions;
  operation.flag = mentions_me;
  operation.at = edited_at;
  operation.shownAt = change_shown_at;
  return runOperation( operation );
}

bool DatabaseMain::markDeletedForEveryone( const QUuid& message_uuid, const QDateTime& deleted_at, const QDateTime& change_shown_at )
{
  // A held reply quoting it is changed in place, as any held message: the
  // operation below reaches only the rows on disk.
  const auto deleted_it = m_pendingChatMessages.constFind( message_uuid );
  VNumber group_id = deleted_it != m_pendingChatMessages.constEnd() ? deleted_it.value().groupId() : ID_INVALID;
  for( auto it = m_pendingChatMessages.begin(); it != m_pendingChatMessages.end(); ++it )
  {
    if( it.value().replyToMessageUuid() == message_uuid && ( group_id == ID_INVALID || it.value().groupId() == group_id ) )
      it.value().markReplyToDeleted();
  }

  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::MarkDeleted;
  operation.messageUuids = { message_uuid };
  operation.at = deleted_at;
  operation.shownAt = change_shown_at;
  return runOperation( operation );
}

bool DatabaseMain::setChangePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetChangePending;
  operation.messageUuids = { message_uuid };
  operation.recipientIds = recipient_ids;
  operation.activeDay = active_day;
  operation.startsWaiting = starts_waiting;
  return runOperation( operation );
}

bool DatabaseMain::setPollVote( const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetPollVote;
  operation.messageUuids = { message_uuid };
  operation.recipientId = voter_id;
  operation.answers = answers;
  operation.at = at;
  return runOperation( operation );
}

bool DatabaseMain::setPollVotePending( const QUuid& message_uuid, const VNumberSet& recipient_ids, int active_day, bool starts_waiting )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::SetPollVotePending;
  operation.messageUuids = { message_uuid };
  operation.recipientIds = recipient_ids;
  operation.activeDay = active_day;
  operation.startsWaiting = starts_waiting;
  return runOperation( operation );
}

bool DatabaseMain::closePoll( const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
                              const QList<ChatPollElector>& absentees, bool record_known )
{
  DatabaseHeldOperation operation;
  operation.kind = DatabaseHeldOperation::Kind::ClosePoll;
  operation.messageUuids = { message_uuid };
  operation.at = closed_at;
  operation.votes = final_votes;
  operation.absentees = absentees;
  operation.flag = record_known;
  return runOperation( operation );
}

bool DatabaseMain::rewriteMessageContent( QSqlDatabase& db, VNumber message_id, const QByteArray& encrypted_payload, const std::function<void( ChatMessage& )>& change,
                                          const QString& extra_assignments, const QVariantList& extra_values )
{
  // The row's place, read here once: none of the extra assignments moves it.
  QSqlQuery place_query( db );
  place_query.prepare( QStringLiteral( "SELECT message_uuid, group_id, sender_id, timestamp FROM messages WHERE id = ?;" ) );
  place_query.addBindValue( static_cast<qulonglong>( message_id ) );
  if( !place_query.exec() || !place_query.next() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain could not read the place of message id" << message_id << ":" << place_query.lastError().text();
    return false;
  }
  const DatabaseSealContext context = DatabaseSealContext::forMessage( QUuid( place_query.value( 0 ).toString() ), static_cast<VNumber>( place_query.value( 1 ).toULongLong() ),
                                                          static_cast<VNumber>( place_query.value( 2 ).toULongLong() ), place_query.value( 3 ).toLongLong() );
  place_query.finish();

  const QJsonDocument json_doc = decryptPayloadToJson( encrypted_payload, context );
  if( !json_doc.isObject() )
    return true; // a row this key cannot read stays as it is: nothing of it could be shown either

  ChatMessage content;
  content.fromJsonObject( json_doc.object() );
  change( content );
  const QByteArray rewritten = encryptPayload( QJsonDocument( content.toJsonObject() ).toJson( QJsonDocument::Compact ), context );
  if( rewritten.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt the rewritten content of message id" << message_id;
    return false;
  }

  QSqlQuery update_query( db );
  update_query.prepare( QStringLiteral( "UPDATE messages SET payload = ?%1 WHERE id = ?;" ).arg( extra_assignments ) );
  update_query.addBindValue( rewritten );
  for( const QVariant& value : extra_values )
    update_query.addBindValue( value );
  update_query.addBindValue( static_cast<qulonglong>( message_id ) );
  if( !update_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to write the rewritten content of message id" << message_id << ":" << update_query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::runOperation( const DatabaseHeldOperation& operation )
{
  DatabaseHeldOperation for_stored_rows = operation;
  for_stored_rows.messageUuids = patchHeldMessages( operation );
  if( for_stored_rows.messageUuids.isEmpty() )
    return true; // every message it names is held in memory, changed there

  if( updateDegradedTierAndCheck() )
  {
    if( m_heldOperations.size() >= c_maxHeldOperations )
    {
      m_heldOperations.removeFirst();
      qCWarning( lcDatabase ) << "DatabaseMain held operation queue full (" << c_maxHeldOperations
                              << ") -- the oldest change to a stored message is dropped; that state is lost on disk, the message is not";
    }
    m_heldOperations.append( for_stored_rows );
    return true;
  }

  return applyOperation( for_stored_rows );
}

QList<QUuid> DatabaseMain::patchHeldMessages( const DatabaseHeldOperation& operation )
{
  QList<QUuid> not_held;
  for( const QUuid& message_uuid : operation.messageUuids )
  {
    auto held_it = m_pendingChatMessages.find( message_uuid );
    if( held_it == m_pendingChatMessages.end() )
    {
      not_held.append( message_uuid );
      continue;
    }

    ChatMessage& held = held_it.value();
    switch( operation.kind )
    {
    case DatabaseHeldOperation::Kind::MarkMessagesRead:
      if( held.senderId() != ID_LOCAL_USER )
      {
        held.addRecipient( ID_LOCAL_USER );
        held.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, std::max( operation.at, held.timestamp() ) );
      }
      break;
    case DatabaseHeldOperation::Kind::SetReceiptState:
      held.updateRecipientState( operation.recipientId, operation.state, operation.at );
      break;
    case DatabaseHeldOperation::Kind::MarkReadBy:
      if( held.recipientState( operation.recipientId ) != ReceiptState::Failed )
        held.updateRecipientState( operation.recipientId, ReceiptState::Read, std::max( operation.at, held.timestamp() ) );
      break;
    case DatabaseHeldOperation::Kind::WithdrawRecipients:
      for( VNumber recipient_id : operation.recipientIds )
        held.removeRecipient( recipient_id );
      break;
    case DatabaseHeldOperation::Kind::SetReaction:
      held.setReaction( operation.recipientId, operation.emoji, operation.at );
      break;
    case DatabaseHeldOperation::Kind::RemoveReaction:
      held.removeReaction( operation.recipientId, held.reaction( operation.recipientId ).timestamp );
      break;
    case DatabaseHeldOperation::Kind::SetReactionPending:
      if( operation.flag )
      {
        held.setPendingReactionRemovalRecipientIds( operation.recipientIds );
      }
      else
      {
        held.setPendingReactionRemovalRecipientIds( VNumberSet() );
        held.setReactionPendingRecipients( ID_LOCAL_USER, operation.recipientIds );
      }
      break;
    case DatabaseHeldOperation::Kind::SetStarred:
      held.setImportant( operation.flag );
      break;
    case DatabaseHeldOperation::Kind::SetVoicePlayed:
      held.setVoicePlayed( true );
      break;
    case DatabaseHeldOperation::Kind::SetCallLength:
      held.setCallLengthMsecs( std::max( held.callLengthMsecs().value_or( operation.lengthMsecs ), operation.lengthMsecs ) );
      break;
    case DatabaseHeldOperation::Kind::SetConvertedVoice:
    {
      ChatMessageAttachment voice = held.attachment();
      voice.takeConvertedVoice( operation.attachment );
      held.setAttachment( voice );
    }
      break;
    case DatabaseHeldOperation::Kind::EditMessageText:
      held.setText( operation.text );
      held.setMentions( operation.mentions );
      held.setMentionsMe( operation.flag );
      held.setEditedAt( operation.at );
      held.setChangeShownAt( operation.shownAt );
      break;
    case DatabaseHeldOperation::Kind::MarkDeleted:
      held.markDeletedForEveryone( operation.at );
      held.setChangeShownAt( operation.shownAt );
      if( held.senderId() != ID_LOCAL_USER && held.recipientState( ID_LOCAL_USER ) != ReceiptState::Read )
      {
        held.addRecipient( ID_LOCAL_USER );
        held.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, std::max( operation.at, held.timestamp() ) );
      }
      break;
    case DatabaseHeldOperation::Kind::SetChangePending:
      held.setPendingChangeRecipientIds( operation.recipientIds );
      break;
    case DatabaseHeldOperation::Kind::SetPollVote:
    case DatabaseHeldOperation::Kind::SetPollVotePending:
    case DatabaseHeldOperation::Kind::ClosePoll:
    {
      ChatPoll poll = held.poll();
      if( operation.kind == DatabaseHeldOperation::Kind::SetPollVote )
        static_cast<void>( poll.setVote( operation.recipientId, operation.answers, operation.at ) );
      else if( operation.kind == DatabaseHeldOperation::Kind::SetPollVotePending )
        static_cast<void>( poll.setVotePendingRecipients( ID_LOCAL_USER, operation.recipientIds ) );
      else
      {
        poll.close( operation.at, operation.votes );
        if( operation.flag )
          poll.setRecord( operation.absentees );
      }
      if( held.isPoll() )
        held.setPoll( poll );
      break;
    }
    }
  }
  return not_held;
}

bool DatabaseMain::applyOperation( const DatabaseHeldOperation& operation )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot change a stored message on closed database";
    return false;
  }

  const QString message_id_of = QStringLiteral( "(SELECT id FROM messages WHERE message_uuid = :message_uuid)" );
  const QString first_uuid = operation.messageUuids.isEmpty() ? QString() : operation.messageUuids.first().toString( QUuid::WithoutBraces );
  const qint64 at_msecs = operation.at.isValid() ? std::max<qint64>( operation.at.toMSecsSinceEpoch(), 1 ) : 1;
  const auto exec = [ &operation ]( QSqlQuery& query )
  {
    if( query.exec() )
      return true;
    qCWarning( lcDatabase ) << "DatabaseMain failed to change a stored message (operation" << static_cast<int>( operation.kind ) << "):" << query.lastError().text();
    return false;
  };

  switch( operation.kind )
  {
  case DatabaseHeldOperation::Kind::MarkMessagesRead:
  case DatabaseHeldOperation::Kind::MarkReadBy:
  {
    DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
    if( !savepoint.isOpen() )
      return false;
    for( qsizetype first = 0; first < operation.messageUuids.size(); first += c_maxBoundValuesPerStatement )
    {
      const QList<QUuid> chunk = operation.messageUuids.mid( first, c_maxBoundValuesPerStatement );
      QSqlQuery query( db );
      if( operation.kind == DatabaseHeldOperation::Kind::MarkMessagesRead )
      {
        // Never earlier than the message itself: its own time is the floor.
        query.prepare( QStringLiteral( "UPDATE messages SET read_at = MAX(?, timestamp, 1), "
                                       "delivered_at = CASE WHEN delivered_at = 0 THEN MAX(?, timestamp, 1) ELSE delivered_at END "
                                       "WHERE message_uuid IN (%1) AND %2;" ).arg( placeholders( chunk.size() ), unreadCondition() ) );
        query.addBindValue( at_msecs );
        query.addBindValue( at_msecs );
      }
      else
      {
        query.prepare( QStringLiteral( "UPDATE message_receipts SET state = %1, waiting = 0, "
                                       "read_at = MAX(?, (SELECT timestamp FROM messages WHERE messages.id = message_receipts.message_id), 1), "
                                       "delivered_at = CASE WHEN delivered_at = 0 THEN MAX(?, (SELECT timestamp FROM messages WHERE messages.id = message_receipts.message_id), 1) ELSE delivered_at END "
                                       "WHERE recipient_id = ? AND state IN (%2, %3, %4) "
                                       "AND message_id IN (SELECT id FROM messages WHERE message_uuid IN (%5));" )
                         .arg( static_cast<int>( ReceiptState::Read ) )
                         .arg( static_cast<int>( ReceiptState::Pending ) ).arg( static_cast<int>( ReceiptState::Sent ) ).arg( static_cast<int>( ReceiptState::Delivered ) )
                         .arg( placeholders( chunk.size() ) ) );
        query.addBindValue( at_msecs );
        query.addBindValue( at_msecs );
        query.addBindValue( static_cast<qulonglong>( operation.recipientId ) );
      }
      for( const QUuid& message_uuid : chunk )
        query.addBindValue( message_uuid.toString( QUuid::WithoutBraces ) );
      if( !exec( query ) )
        return false;
    }
    return savepoint.release();
  }

  case DatabaseHeldOperation::Kind::SetReceiptState:
  {
    // Never lowers a confirmation: Read > Delivered > the rest, as
    // ChatMessage::updateRecipientState() decides it in memory.
    const auto level = []( ReceiptState state ) { return state == ReceiptState::Read ? 2 : ( state == ReceiptState::Delivered ? 1 : 0 ); };
    const bool confirms = operation.state == ReceiptState::Delivered || operation.state == ReceiptState::Read;
    QSqlQuery query( db );
    // A copy that starts waiting again (sent again after it failed) starts
    // its wait again too: its day back to 0, which the next sweep stamps
    // with today, as for a new row. SQLite reads the old row on the right.
    query.prepare( QStringLiteral( "UPDATE message_receipts SET state = :state, waiting = :waiting, "
                                   "queued_active_day = CASE WHEN waiting = 0 AND :waits_again = 1 THEN 0 ELSE queued_active_day END, "
                                   "delivered_at = CASE WHEN :confirms = 1 AND delivered_at = 0 THEN :delivered_at ELSE delivered_at END, "
                                   "read_at = CASE WHEN :is_read = 1 AND read_at = 0 THEN :read_at ELSE read_at END "
                                   "WHERE message_id = %1 AND recipient_id = :recipient_id "
                                   "AND (CASE state WHEN %2 THEN 2 WHEN %3 THEN 1 ELSE 0 END) <= :level;" )
                     .arg( message_id_of )
                     .arg( static_cast<int>( ReceiptState::Read ) ).arg( static_cast<int>( ReceiptState::Delivered ) ) );
    query.bindValue( ":state", static_cast<int>( operation.state ) );
    query.bindValue( ":waiting", isReceiptWaiting( operation.state, operation.groupId ) ? 1 : 0 );
    query.bindValue( ":waits_again", isReceiptWaiting( operation.state, operation.groupId ) ? 1 : 0 );
    query.bindValue( ":confirms", confirms ? 1 : 0 );
    query.bindValue( ":delivered_at", at_msecs );
    query.bindValue( ":is_read", operation.state == ReceiptState::Read ? 1 : 0 );
    query.bindValue( ":read_at", at_msecs );
    query.bindValue( ":message_uuid", first_uuid );
    query.bindValue( ":recipient_id", static_cast<qulonglong>( operation.recipientId ) );
    query.bindValue( ":level", level( operation.state ) );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::WithdrawRecipients:
  {
    QStringList ids;
    for( VNumber recipient_id : operation.recipientIds )
      ids.append( QString::number( recipient_id ) );
    if( ids.isEmpty() )
      return true;
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "DELETE FROM message_receipts WHERE message_id = %1 AND recipient_id IN (%2);" ).arg( message_id_of, ids.join( QLatin1Char( ',' ) ) ) );
    query.bindValue( ":message_uuid", first_uuid );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::SetReaction:
  {
    QSqlQuery query( db );
    // The chat comes from the message's own row: the reaction's copy of it
    // can never disagree with the message.
    query.prepare( "INSERT INTO message_reactions (message_id, reactor_id, emoji, reacted_at, group_id) "
                   "SELECT id, :reactor_id, :emoji, :reacted_at, group_id FROM messages WHERE message_uuid = :message_uuid "
                   "ON CONFLICT(message_id, reactor_id) DO UPDATE SET emoji = excluded.emoji, reacted_at = excluded.reacted_at;" );
    query.bindValue( ":reactor_id", static_cast<qulonglong>( operation.recipientId ) );
    query.bindValue( ":emoji", operation.emoji );
    query.bindValue( ":reacted_at", operation.at.isValid() ? operation.at.toMSecsSinceEpoch() : qint64( 0 ) );
    query.bindValue( ":message_uuid", first_uuid );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::RemoveReaction:
  {
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "DELETE FROM message_reactions WHERE message_id = %1 AND reactor_id = :reactor_id;" ).arg( message_id_of ) );
    query.bindValue( ":message_uuid", first_uuid );
    query.bindValue( ":reactor_id", static_cast<qulonglong>( operation.recipientId ) );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::SetReactionPending:
  case DatabaseHeldOperation::Kind::SetChangePending:
  case DatabaseHeldOperation::Kind::SetPollVotePending:
  {
    // The whole set replaces the old one: a set and a removal never wait
    // together; a kept row keeps its day unless this is a new act.
    QSqlQuery id_query( db );
    id_query.prepare( "SELECT id FROM messages WHERE message_uuid = :message_uuid;" );
    id_query.bindValue( ":message_uuid", first_uuid );
    if( !exec( id_query ) )
      return false;
    if( !id_query.next() )
      return true; // the message is not stored: nothing is owed for it
    const VNumber message_id = static_cast<VNumber>( id_query.value( 0 ).toULongLong() );
    id_query.finish();

    DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
    if( !savepoint.isOpen() )
      return false;
    const bool is_reaction = operation.kind == DatabaseHeldOperation::Kind::SetReactionPending;
    const QString table = is_reaction ? QStringLiteral( "message_reaction_outbox" )
                          : operation.kind == DatabaseHeldOperation::Kind::SetPollVotePending ? QStringLiteral( "message_vote_outbox" ) : QStringLiteral( "message_change_outbox" );
    if( !writeOwedActRows( db, table, message_id,
                           owedTo( operation.recipientIds, is_reaction && operation.flag ), operation.activeDay, operation.startsWaiting ) )
      return false;
    return savepoint.release();
  }

  case DatabaseHeldOperation::Kind::SetStarred:
  case DatabaseHeldOperation::Kind::SetVoicePlayed:
  {
    QSqlQuery query( db );
    query.prepare( operation.kind == DatabaseHeldOperation::Kind::SetStarred
                     ? QStringLiteral( "UPDATE messages SET starred = :value WHERE message_uuid = :message_uuid;" )
                     : QStringLiteral( "UPDATE messages SET voice_played = :value WHERE message_uuid = :message_uuid;" ) );
    query.bindValue( ":value", operation.kind == DatabaseHeldOperation::Kind::SetVoicePlayed || operation.flag ? 1 : 0 );
    query.bindValue( ":message_uuid", first_uuid );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::SetCallLength:
  {
    QSqlQuery query( db );
    query.prepare( QStringLiteral( "UPDATE messages SET call_length_ms = COALESCE( MAX( call_length_ms, :value ), :again ) WHERE message_uuid = :message_uuid;" ) );
    query.bindValue( ":value", operation.lengthMsecs );
    query.bindValue( ":again", operation.lengthMsecs );
    query.bindValue( ":message_uuid", first_uuid );
    return exec( query );
  }

  case DatabaseHeldOperation::Kind::EditMessageText:
  {
    QSqlQuery select_query( db );
    select_query.prepare( "SELECT id, payload FROM messages WHERE message_uuid = :message_uuid;" );
    select_query.bindValue( ":message_uuid", first_uuid );
    if( !exec( select_query ) )
      return false;
    if( !select_query.next() )
      return true; // deleted for me here meanwhile: nothing to edit
    const VNumber message_id = static_cast<VNumber>( select_query.value( 0 ).toULongLong() );
    const QByteArray payload = select_query.value( 1 ).toByteArray();
    select_query.finish();

    const QString text = operation.text;
    const QList<ChatMention> mentions = operation.mentions;
    return rewriteMessageContent( db, message_id, payload, [ &text, &mentions ]( ChatMessage& content ) { content.setText( text ); content.setMentions( mentions ); },
                                  QStringLiteral( ", edited_at = ?, change_shown_at = ?, mentions_me = ?" ),
                                  { operation.at.isValid() ? operation.at.toMSecsSinceEpoch() : qint64( 0 ),
                                    operation.shownAt.isValid() ? operation.shownAt.toMSecsSinceEpoch() : qint64( 0 ), operation.flag ? 1 : 0 } ); // no stamp: rewritten before anyone saw it, never "edited"
  }

  case DatabaseHeldOperation::Kind::SetConvertedVoice:
  {
    QSqlQuery select_query( db );
    select_query.prepare( "SELECT id, payload FROM messages WHERE message_uuid = :message_uuid;" );
    select_query.bindValue( ":message_uuid", first_uuid );
    if( !exec( select_query ) )
      return false;
    if( !select_query.next() )
      return true; // deleted for me here meanwhile: nothing to change
    const VNumber message_id = static_cast<VNumber>( select_query.value( 0 ).toULongLong() );
    const QByteArray payload = select_query.value( 1 ).toByteArray();
    select_query.finish();
    const ChatMessageAttachment converted = operation.attachment;
    return rewriteMessageContent( db, message_id, payload, [ &converted ]( ChatMessage& content )
    {
      ChatMessageAttachment voice = content.attachment();
      voice.takeConvertedVoice( converted );
      content.setAttachment( voice );
    }, QString(), {} );
  }

  case DatabaseHeldOperation::Kind::SetPollVote:
  case DatabaseHeldOperation::Kind::ClosePoll:
  {
    DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
    if( !savepoint.isOpen() )
      return false;

    QSqlQuery select_query( db );
    select_query.prepare( "SELECT id, payload FROM messages WHERE message_uuid = :message_uuid;" );
    select_query.bindValue( ":message_uuid", first_uuid );
    if( !exec( select_query ) )
      return false;
    if( !select_query.next() )
      return savepoint.release(); // deleted for me here meanwhile: no poll to change
    const VNumber message_id = static_cast<VNumber>( select_query.value( 0 ).toULongLong() );
    const QByteArray payload = select_query.value( 1 ).toByteArray();
    select_query.finish();

    // The stored poll judges, as the copy in memory does: an older vote,
    // or any vote once closed, changes nothing.
    const bool is_close = operation.kind == DatabaseHeldOperation::Kind::ClosePoll;
    if( !rewriteMessageContent( db, message_id, payload, [ &operation, is_close ]( ChatMessage& content )
    {
      if( !content.isPoll() )
        return;
      ChatPoll poll = content.poll();
      if( is_close )
      {
        poll.close( operation.at, operation.votes );
        if( operation.flag )
          poll.setRecord( operation.absentees );
      }
      else
        static_cast<void>( poll.setVote( operation.recipientId, operation.answers, operation.at ) );
      content.setPoll( poll );
    }, QString(), {} ) )
      return false;

    if( is_close )
    {
      // The closing carries every vote: ours owed no more.
      QSqlQuery delete_query( db );
      delete_query.prepare( QStringLiteral( "DELETE FROM message_vote_outbox WHERE message_id = :message_id;" ) );
      delete_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
      if( !exec( delete_query ) )
        return false;
    }
    return savepoint.release();
  }

  case DatabaseHeldOperation::Kind::MarkDeleted:
  {
    DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
    if( !savepoint.isOpen() )
      return false;

    QSqlQuery select_query( db );
    select_query.prepare( "SELECT id, payload, group_id, timestamp FROM messages WHERE message_uuid = :message_uuid;" );
    select_query.bindValue( ":message_uuid", first_uuid );
    if( !exec( select_query ) )
      return false;
    if( !select_query.next() )
      return savepoint.release(); // deleted for me here meanwhile: nothing left to delete
    const VNumber message_id = static_cast<VNumber>( select_query.value( 0 ).toULongLong() );
    const QByteArray payload = select_query.value( 1 ).toByteArray();
    const qulonglong group_id = select_query.value( 2 ).toULongLong();
    const qint64 timestamp_msecs = select_query.value( 3 ).toLongLong();
    select_query.finish();

    const QDateTime deleted_at = operation.at;
    // **Never unread**: a received message not read yet is read now --
    // there is nothing left to read; its own time is the floor, as for any read.
    if( !rewriteMessageContent( db, message_id, payload, [ &deleted_at ]( ChatMessage& content ) { content.markDeletedForEveryone( deleted_at ); },
                                QStringLiteral( ", deleted_at = ?, edited_at = 0, change_shown_at = ?, starred = 0, mentions_me = 0, "
                                                "read_at = CASE WHEN sender_id <> %1 AND read_at = 0 THEN MAX(?, timestamp, 1) ELSE read_at END, "
                                                "delivered_at = CASE WHEN sender_id <> %1 AND delivered_at = 0 THEN MAX(?, timestamp, 1) ELSE delivered_at END" ).arg( ID_LOCAL_USER ),
                                { at_msecs, operation.shownAt.isValid() ? operation.shownAt.toMSecsSinceEpoch() : qint64( 0 ), at_msecs, at_msecs } ) )
      return false;

    for( const QString& table : { QStringLiteral( "message_reactions" ), QStringLiteral( "message_reaction_outbox" ), QStringLiteral( "message_vote_outbox" ) } )
    {
      QSqlQuery delete_query( db );
      delete_query.prepare( QStringLiteral( "DELETE FROM %1 WHERE message_id = :message_id;" ).arg( table ) );
      delete_query.bindValue( ":message_id", static_cast<qulonglong>( message_id ) );
      if( !exec( delete_query ) )
        return false;
    }

    // **The replies that quote it lose its words too**: the excerpt is the
    // replier's copy of them. A reply comes after what it quotes, so only
    // the chat's rows from its time on are opened -- by the page index,
    // each payload decrypted: a deletion is rare, the rows few.
    QSqlQuery replies_query( db );
    replies_query.prepare( "SELECT id, payload, message_uuid, sender_id, timestamp FROM messages WHERE group_id = :group_id AND timestamp >= :timestamp AND id <> :id AND deleted_at = 0;" );
    replies_query.bindValue( ":group_id", group_id );
    replies_query.bindValue( ":timestamp", timestamp_msecs );
    replies_query.bindValue( ":id", static_cast<qulonglong>( message_id ) );
    if( !exec( replies_query ) )
      return false;
    QList<std::pair<VNumber, QByteArray>> quoting;
    while( replies_query.next() )
    {
      const QJsonDocument json_doc = decryptPayloadToJson( replies_query.value( 1 ).toByteArray(),
                                                           DatabaseSealContext::forMessage( QUuid( replies_query.value( 2 ).toString() ), static_cast<VNumber>( group_id ),
                                                                               static_cast<VNumber>( replies_query.value( 3 ).toULongLong() ), replies_query.value( 4 ).toLongLong() ) );
      if( json_doc.isObject() && QUuid::fromString( json_doc.object()[ "replyTo" ].toObject()[ "messageUuid" ].toString() ) == operation.messageUuids.first() )
        quoting.append( { static_cast<VNumber>( replies_query.value( 0 ).toULongLong() ), replies_query.value( 1 ).toByteArray() } );
    }
    replies_query.finish();
    for( const auto& [ reply_id, reply_payload ] : std::as_const( quoting ) )
    {
      if( !rewriteMessageContent( db, reply_id, reply_payload, []( ChatMessage& content ) { content.markReplyToDeleted(); }, QString(), {} ) )
        return false;
    }

    return savepoint.release();
  }

  }

  return false;
}

UnreadCounts DatabaseMain::loadUnreadMessageCounts()
{
  UnreadCounts counts;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load unread counts on closed database";
    return counts;
  }

  QSqlQuery query( db );
  // **No index of its own for the mentions**: the unread rows are few,
  // and the partial index already selects them.
  if( !query.exec( QStringLiteral( "SELECT group_id, COUNT(*), SUM(mentions_me) FROM messages INDEXED BY idx_messages_unread WHERE %1 GROUP BY group_id;" ).arg( unreadCondition() ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load unread counts. Error:" << query.lastError().text();
    return counts;
  }

  while( query.next() )
  {
    const VNumber group_id = static_cast<VNumber>( query.value( 0 ).toULongLong() );
    counts.messages.insert( group_id, query.value( 1 ).toInt() );
    if( query.value( 2 ).toInt() > 0 )
      counts.mentions.insert( group_id, query.value( 2 ).toInt() );
  }

  return counts;
}

QList<ChatMessage> DatabaseMain::loadChatMessagesByUuids( const QList<QUuid>& message_uuids )
{
  QList<ChatMessage> result_list;
  if( message_uuids.isEmpty() )
    return result_list;

  QSqlDatabase db = m_connection.database();
  if( db.isOpen() )
  {
    for( qsizetype first = 0; first < message_uuids.size(); first += c_maxBoundValuesPerStatement )
    {
      const QList<QUuid> chunk = message_uuids.mid( first, c_maxBoundValuesPerStatement );
      QSqlQuery query( db );
      query.prepare( QStringLiteral( "SELECT %1 FROM messages WHERE message_uuid IN (%2);" ).arg( messageColumns(), placeholders( chunk.size() ) ) );
      for( const QUuid& message_uuid : chunk )
        query.addBindValue( message_uuid.toString( QUuid::WithoutBraces ) );
      result_list.append( readChatMessages( query, "messages by uuid" ) );
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot query messages by uuid on closed database -- checking only still-pending in-memory messages";
  }

  // Not found in the database (or the database is closed) -- still held only
  // in memory under low-disk-space deferred persistence. Same reasoning as
  // loadChatMessages()'s own merge.
  QSet<QUuid> found;
  for( const ChatMessage& message : std::as_const( result_list ) )
    found.insert( message.messageUuid() );
  for( const QUuid& message_uuid : message_uuids )
  {
    if( found.contains( message_uuid ) )
      continue;
    const auto pending_it = m_pendingChatMessages.constFind( message_uuid );
    if( pending_it != m_pendingChatMessages.constEnd() )
      result_list.append( pending_it.value() );
  }

  return result_list;
}

QSet<QUuid> DatabaseMain::loadWrittenHereMessageUuids()
{
  QSet<QUuid> message_uuids;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return message_uuids;

  QSqlQuery query( db );
  if( !query.exec( QStringLiteral( "SELECT message_uuid FROM messages INDEXED BY idx_messages_written_here WHERE written_here = 1;" ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the rows written here. Error:" << query.lastError().text();
    return message_uuids;
  }
  while( query.next() )
    message_uuids.insert( QUuid( query.value( 0 ).toString() ) );
  return message_uuids;
}

QSet<VNumber> DatabaseMain::loadChatIdsWithMessages()
{
  QSet<VNumber> chat_ids;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load chat ids with messages on closed database";
    return chat_ids;
  }

  QSqlQuery query( db );
  if( !query.exec( QStringLiteral( "%1 SELECT group_id FROM chats WHERE group_id IS NOT NULL;" ).arg( c_chatsSkipScan ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load chat ids with messages. Error:" << query.lastError().text();
    return chat_ids;
  }

  while( query.next() )
    chat_ids.insert( query.value( 0 ).toULongLong() );

  return chat_ids;
}

QHash<VNumber, ChatMessage> DatabaseMain::loadLastMessagePerChat()
{
  QHash<VNumber, ChatMessage> last_messages;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load last messages on closed database";
    return last_messages;
  }

  QSqlQuery query( db );
  query.prepare( QStringLiteral( "%1 SELECT %2 FROM messages WHERE id IN ("
                                 "  SELECT ( SELECT id FROM messages WHERE group_id = chats.group_id ORDER BY timestamp DESC, id DESC LIMIT 1 ) "
                                 "  FROM chats WHERE chats.group_id IS NOT NULL );" ).arg( c_chatsSkipScan, messageColumns() ) );
  const QList<ChatMessage> messages = readChatMessages( query, "the last message of every chat" );
  for( const ChatMessage& message : messages )
    last_messages.insert( message.groupId(), message );

  return last_messages;
}

QHash<VNumber, ChatLastReaction> DatabaseMain::loadLastReactionPerChat()
{
  QHash<VNumber, ChatLastReaction> last_reactions;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the last reactions on closed database";
    return last_reactions;
  }

  // **Linear in the chats, like the last message**: the chats that have a
  // reaction by a skip-scan of the reactions' chat index (one seek per
  // chat for the smallest group_id above the previous one), then per chat
  // the newest time (a correlated MAX() the index answers with one seek;
  // SQLite has no lateral join) and its row, then the message by its
  // primary key. Two reactions at the same millisecond in one chat: the
  // GROUP BY keeps one, either is the last. Never a walk of the reactions.
  QSqlQuery query( db );
  if( !query.exec( QStringLiteral( "%1 SELECT r.group_id, messages.message_uuid, messages.sender_id, r.reactor_id, r.emoji, r.reacted_at "
                                   "FROM chats "
                                   "JOIN message_reactions AS r ON r.group_id = chats.group_id "
                                   "AND r.reacted_at = ( SELECT MAX(reacted_at) FROM message_reactions WHERE group_id = chats.group_id ) "
                                   "JOIN messages ON messages.id = r.message_id "
                                   "WHERE chats.group_id IS NOT NULL "
                                   "GROUP BY chats.group_id;" ).arg( c_reactedChatsSkipScan ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the last reaction of every chat:" << query.lastError().text();
    return last_reactions;
  }

  while( query.next() )
  {
    ChatLastReaction last_reaction;
    last_reaction.messageUuid = QUuid( query.value( 1 ).toString() );
    last_reaction.messageSenderId = static_cast<VNumber>( query.value( 2 ).toULongLong() );
    last_reaction.reactorId = static_cast<VNumber>( query.value( 3 ).toULongLong() );
    last_reaction.emoji = query.value( 4 ).toString();
    last_reaction.timestamp = QDateTime::fromMSecsSinceEpoch( query.value( 5 ).toLongLong(), QTimeZone::UTC );
    if( !ChatMessageReaction::isValidEmoji( last_reaction.emoji ) || !last_reaction.isValid() )
      continue; // a corrupted row: the chat shows its last message
    last_reactions.insert( static_cast<VNumber>( query.value( 0 ).toULongLong() ), last_reaction );
  }
  return last_reactions;
}

QList<QUuid> DatabaseMain::loadOwnMessageUuidsAwaitingReadBy( VNumber group_id, VNumber recipient_id, int limit )
{
  QList<QUuid> uuids;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the messages awaiting a read on closed database";
    return uuids;
  }

  // **CROSS JOIN, not JOIN**: it makes SQLite start from the waiting
  // pairs, never from the chat's rows -- left to itself it walks the chat
  // in its own order and probes each row, the whole history when few wait.
  QSqlQuery query( db );
  query.prepare( "SELECT messages.message_uuid FROM message_receipts INDEXED BY idx_message_receipts_waiting "
                 "CROSS JOIN messages ON messages.id = message_receipts.message_id "
                 "WHERE message_receipts.recipient_id = :recipient_id AND message_receipts.waiting = 1 AND messages.group_id = :group_id "
                 "ORDER BY messages.timestamp DESC, messages.id DESC LIMIT :limit;" );
  query.bindValue( ":recipient_id", static_cast<qulonglong>( recipient_id ) );
  query.bindValue( ":group_id", static_cast<qulonglong>( group_id ) );
  query.bindValue( ":limit", limit );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the messages awaiting a read. Error:" << query.lastError().text();
    return uuids;
  }

  while( query.next() )
    uuids.append( QUuid( query.value( 0 ).toString() ) );

  return uuids;
}

QList<QUuid> DatabaseMain::loadReadMessageUuids( const QList<QUuid>& message_uuids, const QUuid& asker_uuid )
{
  QList<QUuid> read_uuids;
  if( message_uuids.isEmpty() )
    return read_uuids;

  QSqlDatabase db = m_connection.database();
  if( db.isOpen() )
  {
    for( qsizetype first = 0; first < message_uuids.size(); first += c_maxBoundValuesPerStatement )
    {
      const QList<QUuid> chunk = message_uuids.mid( first, c_maxBoundValuesPerStatement );
      QSqlQuery query( db );
      query.prepare( QStringLiteral( "SELECT message_uuid FROM messages WHERE message_uuid IN (%1) AND sender_id <> %2 AND read_at <> 0;" )
                       .arg( placeholders( chunk.size() ) ).arg( ID_LOCAL_USER ) );
      for( const QUuid& message_uuid : chunk )
        query.addBindValue( message_uuid.toString( QUuid::WithoutBraces ) );
      if( !query.exec() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to check which messages are read. Error:" << query.lastError().text();
        continue;
      }
      while( query.next() )
        read_uuids.append( QUuid( query.value( 0 ).toString() ) );
      query.finish();

      if( asker_uuid.isNull() )
        continue;
      // Deleted here once read: the asker's own messages only, by their marks.
      QHash<QByteArray, QUuid> uuid_by_mark;
      for( const QUuid& message_uuid : chunk )
        uuid_by_mark.insert( deletedMessageMark( message_uuid, asker_uuid ), message_uuid );
      query.prepare( QStringLiteral( "SELECT mark FROM deleted_messages WHERE mark IN (%1) AND was_read <> 0;" ).arg( placeholders( uuid_by_mark.size() ) ) );
      for( auto it = uuid_by_mark.cbegin(); it != uuid_by_mark.cend(); ++it )
        query.addBindValue( it.key() );
      if( !query.exec() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to check which deleted messages were read. Error:" << query.lastError().text();
        continue;
      }
      while( query.next() )
      {
        const QUuid message_uuid = uuid_by_mark.value( query.value( 0 ).toByteArray() );
        if( !read_uuids.contains( message_uuid ) )
          read_uuids.append( message_uuid );
      }
    }
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot check read messages on closed database -- checking only still-pending in-memory messages";
  }

  // A message read while it was held in memory for lack of disk space.
  for( const QUuid& message_uuid : message_uuids )
  {
    const auto pending_it = m_pendingChatMessages.constFind( message_uuid );
    if( pending_it != m_pendingChatMessages.constEnd() && pending_it.value().senderId() != ID_LOCAL_USER
        && pending_it.value().recipientState( ID_LOCAL_USER ) == ReceiptState::Read && !read_uuids.contains( message_uuid ) )
      read_uuids.append( message_uuid );
  }

  return read_uuids;
}

QList<ChatMessage> DatabaseMain::loadUndeliveredOutgoingChatMessages()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load undelivered outgoing messages on closed database";
    return {};
  }

  // A recipient still Pending or Sent is in flight by definition (waiting),
  // so the partial index finds it; a reaction or its removal still owed
  // has its outbox row, and so has an edit, a deletion, a closing or a vote still owed.
  QSqlQuery query( db );
  query.prepare( QStringLiteral( "SELECT %1 FROM messages WHERE id IN ("
                                 "  SELECT message_id FROM message_receipts INDEXED BY idx_message_receipts_waiting "
                                 "  WHERE waiting = 1 AND state IN (%2, %3) AND recipient_id <> %4 "
                                 "  UNION SELECT message_id FROM message_reaction_outbox "
                                 "  UNION SELECT message_id FROM message_change_outbox "
                                 "  UNION SELECT message_id FROM message_vote_outbox ) "
                                 "ORDER BY timestamp ASC, id ASC;" )
                   .arg( messageColumns() )
                   .arg( static_cast<int>( ReceiptState::Pending ) )
                   .arg( static_cast<int>( ReceiptState::Sent ) )
                   .arg( ID_LOCAL_USER ) );
  return readChatMessages( query, "the undelivered outgoing messages" );
}

QList<VNumber> DatabaseMain::storedChatIds( bool* ok ) const
{
  QList<VNumber> chat_ids;
  QSqlQuery query( m_connection.database() );
  *ok = query.exec( QStringLiteral( "%1 SELECT group_id FROM chats WHERE group_id IS NOT NULL;" ).arg( c_chatsSkipScan ) );
  if( !*ok )
    qCWarning( lcDatabase ) << "DatabaseMain failed to list the chats with messages:" << query.lastError().text();
  while( *ok && query.next() )
    chat_ids.append( query.value( 0 ).toULongLong() );
  std::ranges::sort( chat_ids );
  return chat_ids;
}

bool DatabaseMain::isInvitationAnswered( VNumber chat_id, VNumber invitation_message_id, const QUuid& invitation_id ) const
{
  // By id, the order they were stored in: the two dates come from two clocks.
  QSqlQuery query( m_connection.database() );
  query.prepare( QStringLiteral( "SELECT %1 FROM messages WHERE group_id = :group_id AND sender_id = %2 AND id > :id;" ).arg( messageColumns() ).arg( ID_LOCAL_USER ) );
  query.bindValue( ":group_id", static_cast<qint64>( chat_id ) );
  query.bindValue( ":id", static_cast<qint64>( invitation_message_id ) );
  const QList<ChatMessage> own_messages = readChatMessages( query, "the answers after an invitation" );
  return std::ranges::any_of( own_messages, [ &invitation_id ]( const ChatMessage& message )
    { return message.isInvitationAnswer() && message.invitationAnswer().invitationId == invitation_id; } );
}

bool DatabaseMain::readPendingKinds( const QByteArray& payload, const DatabaseSealContext& context, VNumber message_id, VNumber chat_id, qint64 now_msecs, MessageRetention::Facts& facts ) const
{
  // The payload alone: this runs for nearly every message of a large chat, and a reaction or a receipt says nothing here.
  const QJsonDocument json_doc = decryptPayloadToJson( payload, context );
  if( !json_doc.isObject() )
    return false;
  ChatMessage message;
  message.fromJsonObject( json_doc.object() );
  facts.isPollOpen = message.isPoll() && !message.poll().isClosed();
  if( message.isInvitation() )
  {
    const GroupInvitation& invitation = message.invitation();
    const bool expired = invitation.expiresAt.isValid() && invitation.expiresAt.toMSecsSinceEpoch() <= now_msecs;
    facts.isInvitationOpen = !expired && !isInvitationAnswered( chat_id, message_id, invitation.invitationId );
  }
  return true;
}

MessageRetentionBatch DatabaseMain::judgeDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages )
{
  MessageRetentionBatch batch;
  batch.next = from;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || max_messages <= 0 )
  {
    batch.ok = false;
    return batch;
  }

  const QList<VNumber> chat_ids = storedChatIds( &batch.ok );
  if( !batch.ok )
    return batch;

  // Both dates before the rule's: due from the later of the two. The page
  // index serves the first as one range, in the order the cursor keeps.
  const auto state_number = []( FileTransferState state ) { return QString::number( static_cast<int>( state ) ); };
  const QStringList running_states{ state_number( FileTransferState::Accepted ), state_number( FileTransferState::Requesting ), state_number( FileTransferState::Transferring ) };
  const QStringList offered_states{ state_number( FileTransferState::Offered ), state_number( FileTransferState::Paused ) };
  QSqlQuery query( db );
  query.prepare( QStringLiteral(
    "SELECT m.id, m.message_uuid, m.timestamp, m.sender_id <> %1 AND m.read_at = 0, m.starred,"
    " m.sender_id = %1 AND EXISTS (SELECT 1 FROM message_receipts r WHERE r.message_id = m.id AND r.state IN (%2, %3)),"
    " EXISTS (SELECT 1 FROM message_change_outbox c WHERE c.message_id = m.id)"
    "  OR EXISTS (SELECT 1 FROM message_reaction_outbox o WHERE o.message_id = m.id)"
    "  OR EXISTS (SELECT 1 FROM message_vote_outbox v WHERE v.message_id = m.id),"
    " EXISTS (SELECT 1 FROM file_transfers f WHERE f.message_uuid = m.message_uuid),"
    " EXISTS (SELECT 1 FROM file_transfers f WHERE f.message_uuid = m.message_uuid AND f.state IN (%4)),"
    " EXISTS (SELECT 1 FROM file_transfers f WHERE f.message_uuid = m.message_uuid AND f.state IN (%5)),"
    " COALESCE((SELECT h.since_active_day FROM message_pending_holds h WHERE h.message_id = m.id), 0),"
    " m.sender_id, m.payload"
    " FROM messages m WHERE m.group_id = :group_id AND (m.timestamp, m.id) > (:timestamp, :id)"
    " AND m.timestamp < :due_before AND m.delivered_at < :due_before_too"
    " ORDER BY m.timestamp, m.id LIMIT :limit;" )
      .arg( ID_LOCAL_USER ).arg( static_cast<int>( ReceiptState::Pending ) ).arg( static_cast<int>( ReceiptState::Sent ) )
      .arg( running_states.join( QLatin1Char( ',' ) ), offered_states.join( QLatin1Char( ',' ) ) ) );

  for( const VNumber chat_id : chat_ids )
  {
    if( chat_id < from.chatId )
      continue;
    const qint64 due_before = sweep.dueBeforeOf( chat_id );
    if( due_before == MessageRetention::c_nothingDue )
      continue;

    const MessageRetentionCursor start = chat_id == from.chatId ? from : MessageRetentionCursor{ chat_id };
    const int wanted = max_messages - batch.judged;
    query.bindValue( ":group_id", static_cast<qint64>( chat_id ) );
    query.bindValue( ":timestamp", start.timestamp );
    query.bindValue( ":id", static_cast<qint64>( start.messageId ) );
    query.bindValue( ":due_before", due_before );
    query.bindValue( ":due_before_too", due_before );
    query.bindValue( ":limit", wanted );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to read the messages due of chat" << chat_id << ":" << query.lastError().text();
      batch = MessageRetentionBatch{};
      batch.ok = false;
      return batch;
    }

    int found = 0;
    while( query.next() )
    {
      ++found;
      const VNumber message_id = query.value( 0 ).toULongLong();
      const QUuid message_uuid( query.value( 1 ).toString() );
      batch.next = MessageRetentionCursor{ chat_id, query.value( 2 ).toLongLong(), message_id };

      MessageRetention::Facts facts;
      facts.isUnread = query.value( 3 ).toBool();
      facts.isStarred = query.value( 4 ).toBool();
      facts.isUndelivered = query.value( 5 ).toBool();
      facts.isActOwed = query.value( 6 ).toBool();
      facts.isTransferRunning = query.value( 8 ).toBool();
      facts.isFileOffered = query.value( 9 ).toBool();
      facts.isPinned = sweep.pinnedMessageUuids.contains( message_uuid );
      facts.pendingSinceActiveDay = query.value( 10 ).toInt();

      MessageRetention::Verdict verdict = MessageRetention::judge( facts, sweep.todayActiveDay, sweep.pendingTermActiveDays );
      if( verdict == MessageRetention::Verdict::Delete && !MessageRetention::isPending( facts ) )
      {
        // Nothing in clear keeps it: only now is its payload worth opening.
        const VNumber sender_id = query.value( 11 ).toULongLong();
        if( !readPendingKinds( query.value( 12 ).toByteArray(), DatabaseSealContext::forMessage( message_uuid, chat_id, sender_id, batch.next.timestamp ),
                               message_id, chat_id, sweep.nowMsecs, facts ) )
          continue;
        if( sender_id == ID_LOCAL_USER )
          facts.isInvitationOpen = false; // ours: theirs to answer
        verdict = MessageRetention::judge( facts, sweep.todayActiveDay, sweep.pendingTermActiveDays );
      }

      if( verdict == MessageRetention::Verdict::StartPending )
        batch.startPending.append( message_uuid );
      if( verdict != MessageRetention::Verdict::Delete )
        continue;
      batch.expired[ chat_id ].append( message_uuid );
      if( query.value( 7 ).toBool() )
        batch.withTransfers.append( message_uuid );
    }
    query.finish();
    batch.judged += found;
    if( found == wanted )
    {
      batch.isLast = false; // full: the next batch goes on from here, and may find nothing
      return batch;
    }
  }
  return batch;
}

MessageRetentionBatch DatabaseMain::deleteDueMessages( const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages )
{
  const auto failed = []()
  {
    MessageRetentionBatch nothing;
    nothing.ok = false;
    return nothing;
  };
  if( updateDegradedTierAndCheck() )
    return failed(); // while writes are held, the next sweep that can write does it

  QSqlDatabase db = m_connection.database();
  DatabaseSavepoint savepoint( m_connection.connectionName(), c_retentionSavepointName );
  if( !savepoint.isOpen() )
    return failed();

  MessageRetentionBatch batch = judgeDueMessages( sweep, from, max_messages );
  if( !batch.ok )
    return failed();

  QSqlQuery hold_query( db );
  hold_query.prepare( "INSERT OR IGNORE INTO message_pending_holds (message_id, since_active_day) SELECT id, :today FROM messages WHERE message_uuid = :message_uuid;" );
  for( const QUuid& message_uuid : std::as_const( batch.startPending ) )
  {
    hold_query.bindValue( ":today", sweep.todayActiveDay );
    hold_query.bindValue( ":message_uuid", message_uuid.toString( QUuid::WithoutBraces ) );
    if( !hold_query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to write the day a message is held from:" << hold_query.lastError().text();
      return failed();
    }
  }

  for( const QUuid& message_uuid : std::as_const( batch.withTransfers ) )
  {
    const QList<FileTransferRecord> transfers = loadFileTransfersByMessageId( message_uuid );
    for( const FileTransferRecord& transfer : transfers )
    {
      if( !removeFileTransfer( transfer.messageId, transfer.peerUuid, transfer.direction ) )
        return failed();
    }
    batch.transfers.append( transfers );
  }

  // The recipients', reactions', outbox and hold rows go with them: ON DELETE CASCADE.
  QList<DeletedMessage> deleted_messages;
  QSqlQuery read_query( db );
  read_query.prepare( "SELECT sender_id, read_at FROM messages WHERE message_uuid = :message_uuid;" );
  QSqlQuery delete_query( db );
  delete_query.prepare( "DELETE FROM messages WHERE message_uuid = :message_uuid;" );
  for( const QList<QUuid>& message_uuids : std::as_const( batch.expired ) )
  {
    for( const QUuid& message_uuid : message_uuids )
    {
      const QString uuid_text = message_uuid.toString( QUuid::WithoutBraces );
      read_query.bindValue( ":message_uuid", uuid_text );
      delete_query.bindValue( ":message_uuid", uuid_text );
      if( !read_query.exec() || !read_query.next() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to read a message to delete:" << read_query.lastError().text();
        return failed();
      }
      deleted_messages.append( DeletedMessage{ message_uuid, read_query.value( 0 ).toULongLong(), read_query.value( 1 ).toLongLong() != 0 } );
      read_query.finish();
      if( !delete_query.exec() )
      {
        qCWarning( lcDatabase ) << "DatabaseMain failed to delete a message past its time:" << delete_query.lastError().text();
        return failed();
      }
    }
  }
  if( !markDeletedMessages( deleted_messages, sweep.todayActiveDay ) || !savepoint.release() )
    return failed();

  for( auto it = batch.expired.constBegin(); it != batch.expired.constEnd(); ++it )
  {
    const QList<ChatMessage> newest = loadChatMessages( it.key(), ID_INVALID, 1 );
    if( !newest.isEmpty() )
      batch.lastMessages.insert( it.key(), newest.first() );
  }
  return batch;
}

QUuid DatabaseMain::storedUserUuid( VNumber user_id ) const
{
  // Held in memory while writes are held: the freshest, and maybe the only one.
  const auto held_it = m_pendingUsers.constFind( user_id );
  if( held_it != m_pendingUsers.constEnd() )
    return held_it.value().privateUuid();

  QSqlQuery query( m_connection.database() );
  query.prepare( "SELECT uuid FROM users WHERE id = :id;" );
  query.bindValue( ":id", static_cast<qint64>( user_id ) );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to read the uuid of user" << user_id << ":" << query.lastError().text();
    return QUuid();
  }
  return query.next() ? QUuid( query.value( 0 ).toString() ) : QUuid();
}

bool DatabaseMain::markDeletedMessages( const QList<DeletedMessage>& deleted_messages, int active_day )
{
  QHash<VNumber, QUuid> uuid_by_sender; // a chat has many messages and few senders
  QSqlQuery query( m_connection.database() );
  query.prepare( "INSERT INTO deleted_messages (mark, active_day, was_read) VALUES (:mark, :active_day, :was_read) "
                 "ON CONFLICT(mark) DO UPDATE SET active_day = excluded.active_day, was_read = MAX(was_read, excluded.was_read);" );
  int unknown_senders = 0;
  for( const DeletedMessage& deleted : deleted_messages )
  {
    if( deleted.senderId == ID_LOCAL_USER )
      continue; // nobody sends us our own
    auto uuid_it = uuid_by_sender.constFind( deleted.senderId );
    if( uuid_it == uuid_by_sender.constEnd() )
      uuid_it = uuid_by_sender.insert( deleted.senderId, storedUserUuid( deleted.senderId ) );
    if( uuid_it.value().isNull() )
    {
      ++unknown_senders; // no user to be sent it again by
      continue;
    }
    query.bindValue( ":mark", deletedMessageMark( deleted.messageUuid, uuid_it.value() ) );
    query.bindValue( ":active_day", active_day );
    query.bindValue( ":was_read", deleted.wasRead ? 1 : 0 );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to mark a deleted message:" << query.lastError().text();
      return false;
    }
  }
  if( unknown_senders > 0 )
    qCDebug( lcDatabase ) << "DatabaseMain left no mark for" << unknown_senders << "deleted message(s) whose sender has no row";
  return true;
}

bool DatabaseMain::wasDeletedHere( const QUuid& message_uuid, const QList<QUuid>& possible_senders )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return false;

  QSqlQuery query( db );
  query.prepare( "SELECT 1 FROM deleted_messages WHERE mark = :mark;" );
  for( const QUuid& sender_uuid : possible_senders )
  {
    if( sender_uuid.isNull() )
      continue;
    query.bindValue( ":mark", deletedMessageMark( message_uuid, sender_uuid ) );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain could not look for a deleted message's mark:" << query.lastError().text();
      return false;
    }
    if( query.next() )
      return true;
    query.finish();
  }
  return false;
}

int DatabaseMain::expireDeletedMessageMarks( int today_active_day, int term_active_days )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() || today_active_day <= 0 || updateDegradedTierAndCheck() )
    return 0; // while writes are held, the next sweep that can write does it

  QSqlQuery stamp_query( db );
  stamp_query.prepare( "UPDATE deleted_messages SET active_day = :today WHERE active_day = 0;" );
  stamp_query.bindValue( ":today", today_active_day );
  if( !stamp_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to stamp the deleted messages' marks with today:" << stamp_query.lastError().text();
    return 0;
  }
  if( term_active_days <= 0 )
    return 0; // 0: kept for ever

  QSqlQuery delete_query( db );
  delete_query.prepare( "DELETE FROM deleted_messages WHERE active_day <= :last_day;" );
  delete_query.bindValue( ":last_day", today_active_day - term_active_days );
  if( !delete_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to forget the old marks of deleted messages:" << delete_query.lastError().text();
    return 0;
  }
  const int forgotten = delete_query.numRowsAffected();
  if( forgotten > 0 )
    qCDebug( lcDatabase ) << "DatabaseMain forgot" << forgotten << "mark(s) of messages deleted" << term_active_days << "active day(s) ago or more";
  return forgotten;
}

bool DatabaseMain::removeChatMessage( const QUuid& message_uuid, int active_day )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove chat message on closed database";
    return false;
  }

  // The row and its mark together, or neither.
  DatabaseSavepoint savepoint( m_connection.connectionName(), c_messageSavepointName );
  if( !savepoint.isOpen() )
    return false;

  QList<DeletedMessage> deleted_messages;
  const auto held_it = m_pendingChatMessages.constFind( message_uuid );
  if( held_it != m_pendingChatMessages.constEnd() )
    deleted_messages.append( DeletedMessage{ message_uuid, held_it.value().senderId(), held_it.value().recipientState( ID_LOCAL_USER ) == ReceiptState::Read } );

  QSqlQuery query( db );
  query.prepare( "SELECT sender_id, read_at FROM messages WHERE message_uuid = :message_uuid;" );
  query.bindValue( ":message_uuid", message_uuid.toString( QUuid::WithoutBraces ) );
  bool ok = query.exec();
  if( ok && query.next() )
    deleted_messages.append( DeletedMessage{ message_uuid, query.value( 0 ).toULongLong(), query.value( 1 ).toLongLong() != 0 } );
  query.finish();

  // The recipients', reactions' and outbox rows go with it: ON DELETE CASCADE.
  if( ok )
  {
    query.prepare( "DELETE FROM messages WHERE message_uuid = :message_uuid;" );
    query.bindValue( ":message_uuid", message_uuid.toString( QUuid::WithoutBraces ) );
    ok = query.exec();
  }
  if( !ok )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove chat message" << qPrintable( message_uuid.toString( QUuid::WithoutBraces ) )
               << "Error:" << query.lastError().text();
    return false;
  }
  if( !markDeletedMessages( deleted_messages, active_day ) || !savepoint.release() )
    return false;

  // Held in memory while writes are held: it would be written at the next flush.
  if( m_pendingChatMessages.remove( message_uuid ) > 0 )
    m_pendingChatMessageOrder.removeOne( message_uuid );
  return true;
}

QList<QUuid> DatabaseMain::removeChatMessages( VNumber chat_id, bool* ok, int active_day )
{
  if( ok != nullptr )
    *ok = false;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove the messages of chat" << chat_id << "on closed database";
    return {};
  }

  QList<QUuid> removed;
  // Held in memory while writes are held: they belong to the chat too.
  // **Deliberately a set beside the list**: a held message may have a row
  // as well, and the rows below are as many as the chat's messages -- a
  // search of the growing list for each would be quadratic.
  // Dropped from memory only once the rows are gone: a delete that fails leaves them all.
  QSet<QUuid> held_removed;
  QList<DeletedMessage> deleted_messages; // what leaves a mark
  for( auto it = m_pendingChatMessages.cbegin(); it != m_pendingChatMessages.cend(); ++it )
  {
    if( it.value().groupId() != chat_id )
      continue;
    removed.append( it.key() );
    held_removed.insert( it.key() );
    deleted_messages.append( DeletedMessage{ it.key(), it.value().senderId(), it.value().recipientState( ID_LOCAL_USER ) == ReceiptState::Read } );
  }

  const bool own_transaction = db.transaction(); // false inside a write batch: its commit covers this too
  QSqlQuery query( db );
  query.prepare( "SELECT message_uuid, sender_id, read_at FROM messages WHERE group_id = :group_id;" );
  query.bindValue( ":group_id", static_cast<qint64>( chat_id ) );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to read the messages of chat" << chat_id << "Error:" << query.lastError().text();
    if( own_transaction )
      db.rollback();
    return {};
  }
  while( query.next() )
  {
    const QUuid message_uuid( query.value( 0 ).toString() );
    if( !held_removed.contains( message_uuid ) )
      removed.append( message_uuid );
    deleted_messages.append( DeletedMessage{ message_uuid, query.value( 1 ).toULongLong(), query.value( 2 ).toLongLong() != 0 } );
  }
  query.finish();

  // The recipients', reactions' and outbox rows go with them: ON DELETE CASCADE.
  query.prepare( "DELETE FROM messages WHERE group_id = :group_id;" );
  query.bindValue( ":group_id", static_cast<qint64>( chat_id ) );
  if( !query.exec() || !markDeletedMessages( deleted_messages, active_day ) || ( own_transaction && !commitTransaction( db ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove the messages of chat" << chat_id << "Error:" << query.lastError().text() << db.lastError().text();
    if( own_transaction )
      db.rollback();
    return {};
  }

  for( const QUuid& message_uuid : std::as_const( held_removed ) )
  {
    m_pendingChatMessages.remove( message_uuid );
    m_pendingChatMessageOrder.removeOne( message_uuid );
  }
  if( ok != nullptr )
    *ok = true;
  return removed;
}

int DatabaseMain::moveChatMessages( VNumber from_chat_id, VNumber to_chat_id, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot move the messages of chat" << from_chat_id << "on closed database";
    return 0;
  }

  const bool own_transaction = db.transaction(); // false inside a write batch: its commit covers this too
  QSqlQuery query( db );
  // **Each moved payload is sealed again for its new chat**: the chat id is
  // part of the place a payload is bound to, so the column never changes
  // without its payload. One decryption and one encryption a row, once per
  // merge; a payload this key cannot open moves as it is (it was unreadable
  // already).
  query.prepare( "SELECT id, message_uuid, sender_id, timestamp, payload FROM messages WHERE group_id = :from_chat;" );
  query.bindValue( ":from_chat", static_cast<qint64>( from_chat_id ) );
  bool messages_moved = query.exec();
  struct MovedRow
  {
    qulonglong id;
    QByteArray payload;
  };
  QList<MovedRow> moved_rows;
  while( messages_moved && query.next() )
  {
    const QUuid message_uuid( query.value( 1 ).toString() );
    const VNumber sender_id = static_cast<VNumber>( query.value( 2 ).toULongLong() );
    const qint64 timestamp_msecs = query.value( 3 ).toLongLong();
    const QByteArray stored = query.value( 4 ).toByteArray();
    const QByteArray plaintext = m_cipher.decrypt( stored, DatabaseSealContext::forMessage( message_uuid, from_chat_id, sender_id, timestamp_msecs ) );
    QByteArray resealed = stored;
    if( !plaintext.isNull() )
    {
      resealed = m_cipher.encrypt( plaintext, DatabaseSealContext::forMessage( message_uuid, to_chat_id, sender_id, timestamp_msecs ) );
      if( resealed.isEmpty() )
        messages_moved = false;
    }
    moved_rows.append( MovedRow{ query.value( 0 ).toULongLong(), resealed } );
  }
  query.finish();
  query.prepare( "UPDATE messages SET group_id = :to_chat, payload = :payload WHERE id = :id;" );
  for( const MovedRow& row : std::as_const( moved_rows ) )
  {
    if( !messages_moved )
      break;
    query.bindValue( ":to_chat", static_cast<qint64>( to_chat_id ) );
    query.bindValue( ":payload", row.payload );
    query.bindValue( ":id", row.id );
    messages_moved = query.exec();
  }
  const int messages_rows = messages_moved ? static_cast<int>( moved_rows.size() ) : 0;
  query.finish();
  // A reaction keeps its message's chat, copied at the write: it follows.
  query.prepare( "UPDATE message_reactions SET group_id = :to_chat WHERE group_id = :from_chat;" );
  query.bindValue( ":to_chat", static_cast<qint64>( to_chat_id ) );
  query.bindValue( ":from_chat", static_cast<qint64>( from_chat_id ) );
  if( !messages_moved || !query.exec() || ( own_transaction && !commitTransaction( db ) ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to move the messages of chat" << from_chat_id << "to chat" << to_chat_id
                            << "Error:" << query.lastError().text() << db.lastError().text();
    if( own_transaction )
      db.rollback();
    return 0;
  }

  // Held in memory while writes are held: they belong to the chat too, moved once the rows are.
  int moved = qMax( 0, messages_rows );
  for( ChatMessage& held : m_pendingChatMessages )
  {
    if( held.groupId() != from_chat_id )
      continue;
    held.setGroupId( to_chat_id );
    ++moved;
  }

  if( ok != nullptr )
    *ok = true;
  return moved;
}

VNumber DatabaseMain::maxUserId()
{
  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot retrieve max user ID on closed database";
    return ID_START;
  }

  QSqlQuery query( db );
  if(!query.exec( "SELECT MAX(id) FROM users;" ))
  {
    qCWarning( lcDatabase ) << "DatabaseMain maxUserId query failed:" << query.lastError().text();
    return ID_START;
  }

  // ID_START (VNumberManager's own counter floor), never ID_INVALID/0 -- an
  // empty users table must seed the counter to exactly what its own
  // constructor already defaults to, not one below ID_LOCAL_USER.
  if( query.next() )
  {
    const QVariant max_id = query.value( 0 );
    return max_id.isNull() ? ID_START : static_cast<VNumber>( max_id.toULongLong() );
  }

  return ID_START;
}

bool DatabaseMain::rawSaveUser( const User& user )
{
  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save user on closed database";
    return false;
  }

  const QJsonObject json_obj = user.toJsonObject();
  const QJsonDocument json_doc( json_obj );
  const QByteArray encrypted_payload = encryptPayload( json_doc.toJson( QJsonDocument::Compact ),
                                                       idAndUuidSealContext( QLatin1StringView( "users" ), user.id(), user.privateUuid() ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt user ID" << user.id() << "-- not saving it";
    return false;
  }

  // **The other row holding this uuid goes only with this one's save**:
  // sealed first, both statements in one savepoint, so a failed save
  // never leaves the uuid with no row at all.
  DatabaseSavepoint savepoint( m_connection.connectionName(), c_ownerRowSavepointName );
  if( !savepoint.isOpen() || !deleteOtherRowWithUuid( db, QLatin1StringView( "users" ), user.id(), user.privateUuid() ) )
    return false;

  // **An upsert setting only the columns this build knows**: one a later build added keeps its value.
  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO users (id, uuid, last_modified, last_connection, payload) "
    "VALUES (:id, :uuid, :last_modified, :last_connection, :payload) "
    "ON CONFLICT(id) DO UPDATE SET uuid = excluded.uuid, last_modified = excluded.last_modified, "
    "last_connection = excluded.last_connection, payload = excluded.payload;"
  );

  query.bindValue( ":id", static_cast<qulonglong>( user.id() ) );
  query.bindValue( ":uuid", user.privateUuid().toString( QUuid::WithoutBraces ) );
  query.bindValue( ":last_modified", user.profile().lastModified().isValid()
    ? user.profile().lastModified().toMSecsSinceEpoch() : 0 );
  // Same value as the payload's own embedded "lastConnection" field
  // (see User::toJsonObject()) -- duplicated into a top-level column
  // purely so it stays queryable in SQL without decrypting payload; the
  // payload's own copy remains the one actually restored on loadUsers().
  query.bindValue( ":last_connection", user.lastConnection().isValid()
    ? user.lastConnection().toMSecsSinceEpoch() : 0 );
  query.bindValue( ":payload", encrypted_payload );

  if(!query.exec())
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save user ID" << user.id()
               << "Error:" << query.lastError().text();
    return false;
  }

  query.finish();
  return savepoint.release();
}

bool DatabaseMain::saveUser( const User& user )
{
  if( updateDegradedTierAndCheck() )
  {
    m_pendingUsers.insert( user.id(), user );
    return false;
  }

  const bool saved = rawSaveUser( user );
  if( saved )
    m_pendingUsers.remove( user.id() ); // a previously-deferred copy is now genuinely durable

  return saved;
}

QList<User> DatabaseMain::loadUsers()
{
  QList<User> result_list;

  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load users on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if(!query.exec( "SELECT id, uuid, payload FROM users;" ))
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load users:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 2 ).toByteArray(),
                                                         idAndUuidSealContext( QLatin1StringView( "users" ), static_cast<VNumber>( query.value( 0 ).toULongLong() ),
                                                                               QUuid( query.value( 1 ).toString() ) ) );

    if( json_doc.isObject() )
    {
      User user;
      user.fromJsonObject( json_doc.object() );
      result_list.append( user );
    }
  }

  return result_list;
}

bool DatabaseMain::removeUser( VNumber user_id )
{
  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove user on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM users WHERE id = :id;" );
  query.bindValue( ":id", static_cast<qulonglong>( user_id ) );

  if(!query.exec())
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove user ID" << user_id
               << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

VNumber DatabaseMain::maxGroupId()
{
  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot retrieve max group ID on closed database";
    return ID_START;
  }

  QSqlQuery query( db );
  if(!query.exec( "SELECT MAX(id) FROM groups;" ))
  {
    qCWarning( lcDatabase ) << "DatabaseMain maxGroupId query failed:" << query.lastError().text();
    return ID_START;
  }

  if( query.next() )
  {
    const QVariant max_id = query.value( 0 );
    return max_id.isNull() ? ID_START : static_cast<VNumber>( max_id.toULongLong() );
  }

  return ID_START;
}

bool DatabaseMain::rawSaveGroup( const Group& group )
{
  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save group on closed database";
    return false;
  }

  const QJsonObject json_obj = group.toJsonObject();
  const QJsonDocument json_doc( json_obj );
  const QByteArray encrypted_payload = encryptPayload( json_doc.toJson( QJsonDocument::Compact ),
                                                       idAndUuidSealContext( QLatin1StringView( "groups" ), group.id(), group.privateUuid() ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt group ID" << group.id() << "-- not saving it";
    return false;
  }

  // As rawSaveUser(): the other row holding this uuid goes only with this one's save.
  DatabaseSavepoint savepoint( m_connection.connectionName(), c_ownerRowSavepointName );
  if( !savepoint.isOpen() || !deleteOtherRowWithUuid( db, QLatin1StringView( "groups" ), group.id(), group.privateUuid() ) )
    return false;

  // An upsert, as rawSaveUser()'s.
  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO groups (id, uuid, last_modified, payload) "
    "VALUES (:id, :uuid, :last_modified, :payload) "
    "ON CONFLICT(id) DO UPDATE SET uuid = excluded.uuid, last_modified = excluded.last_modified, payload = excluded.payload;"
  );

  // The most recently changed of the group's independently-versioned
  // fields -- there is no single Group::lastModified(), see its own
  // class comment -- is the natural indexed column value; the JSON
  // payload itself is still the source of truth for each field's own
  // timestamp.
  const QDateTime most_recent = std::max( { group.nameLastModified(), group.membersLastModified(), group.adminsLastModified() } );

  query.bindValue( ":id", static_cast<qulonglong>( group.id() ) );
  query.bindValue( ":uuid", group.privateUuid().toString( QUuid::WithoutBraces ) );
  query.bindValue( ":last_modified", most_recent.isValid() ? most_recent.toMSecsSinceEpoch() : 0 );
  query.bindValue( ":payload", encrypted_payload );

  if(!query.exec())
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save group ID" << group.id()
               << "Error:" << query.lastError().text();
    return false;
  }

  query.finish();
  return savepoint.release();
}

bool DatabaseMain::saveGroup( const Group& group )
{
  if( updateDegradedTierAndCheck() )
  {
    m_pendingGroups.insert( group.id(), group );
    return false;
  }

  const bool saved = rawSaveGroup( group );
  if( saved )
    m_pendingGroups.remove( group.id() ); // a previously-deferred copy is now genuinely durable

  return saved;
}

QList<Group> DatabaseMain::loadGroups()
{
  QList<Group> result_list;

  QSqlDatabase db = m_connection.database();
  if(!db.isOpen())
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load groups on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if(!query.exec( "SELECT id, uuid, payload FROM groups;" ))
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load groups:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 2 ).toByteArray(),
                                                         idAndUuidSealContext( QLatin1StringView( "groups" ), static_cast<VNumber>( query.value( 0 ).toULongLong() ),
                                                                               QUuid( query.value( 1 ).toString() ) ) );

    if( json_doc.isObject() )
    {
      Group group;
      group.fromJsonObject( json_doc.object() );
      result_list.append( group );
    }
  }

  return result_list;
}

bool DatabaseMain::saveFileTransfer( const FileTransferRecord& record )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save file transfer on closed database";
    return false;
  }

  QJsonObject names;
  names[ "localPath" ] = record.localPath;
  names[ "fileName" ] = record.fileName;
  names[ "sourcePath" ] = record.sourcePath;
  if( record.sourceModifiedMsecs != 0 )
    names[ "sourceModifiedMsecs" ] = QString::number( record.sourceModifiedMsecs ); // as text: a JSON double holds no exact 64-bit number
  if( record.savedModifiedMsecs != 0 )
    names[ "savedModifiedMsecs" ] = QString::number( record.savedModifiedMsecs );
  if( !record.savedFileId.isEmpty() )
    names[ "savedFileId" ] = record.savedFileId;
  const QByteArray payload = encryptPayload( QJsonDocument( names ).toJson( QJsonDocument::Compact ),
                                             fileTransferSealContext( record.messageId, record.peerUuid, static_cast<int>( record.direction ) ) );
  if( payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt file transfer" << record.messageId << "-- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO file_transfers "
    "(message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by) "
    "VALUES (:message_uuid, :peer_uuid, :direction, :payload, :content_hash, :file_size, :bytes_checkpoint, :state, :updated_at, :vault_kind, :offered_active_day, :reject_reason, :held_by) "
    "ON CONFLICT(message_uuid, peer_uuid, direction) DO UPDATE SET payload = excluded.payload, content_hash = excluded.content_hash, "
    "file_size = excluded.file_size, bytes_checkpoint = excluded.bytes_checkpoint, state = excluded.state, updated_at = excluded.updated_at, "
    "vault_kind = excluded.vault_kind, offered_active_day = excluded.offered_active_day, reject_reason = excluded.reject_reason, "
    "held_by = excluded.held_by;" // an upsert, as rawSaveUser()'s
  );

  query.bindValue( ":message_uuid", record.messageId.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", record.peerUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( record.direction ) );
  // **The names and paths are sealed**: no query filters on them, and
  // every file ever sent or received, with where it lies on this disk, is
  // not for whoever copies the file. record.localPath is legitimately empty
  // for a Receive-side row still Offered (no destination decided until
  // acceptFileTransfer()).
  query.bindValue( ":payload", payload );
  query.bindValue( ":content_hash", record.contentHash );
  query.bindValue( ":file_size", static_cast<qint64>( record.fileSize ) );
  query.bindValue( ":bytes_checkpoint", static_cast<qint64>( record.bytesCheckpoint ) );
  query.bindValue( ":state", static_cast<int>( record.state ) );
  query.bindValue( ":updated_at", record.updatedAt.isValid() ? record.updatedAt.toMSecsSinceEpoch() : 0 );
  query.bindValue( ":vault_kind", record.vaultKind ? static_cast<int>( *record.vaultKind ) + 1 : 0 );
  query.bindValue( ":offered_active_day", record.offeredActiveDay );
  query.bindValue( ":reject_reason", record.rejectReason ? static_cast<int>( *record.rejectReason ) : -1 );
  query.bindValue( ":held_by", static_cast<int>( record.state == FileTransferState::Paused ? record.heldBy : FileTransferHold::None ) ); // only a Paused row is held

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save file transfer" << record.messageId
               << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::updateFileTransferState( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot update file transfer state on closed database";
    return false;
  }

  QSqlQuery query( db );
  // Canceled is final: a late update from a canceled transfer's own teardown never reopens it.
  // **The one place a hold ends**: out of Paused it is gone. Paused again by no person (a 5.x engine's report, say) leaves a person's hold.
  query.prepare( "UPDATE file_transfers SET state = :state, updated_at = :updated_at, "
                 "held_by = CASE WHEN :paused = 0 THEN 0 WHEN :held_by <> 0 THEN :held_by ELSE held_by END "
                 "WHERE message_uuid = :message_uuid AND peer_uuid = :peer_uuid AND direction = :direction AND state <> :canceled;" );
  query.bindValue( ":state", static_cast<int>( state ) );
  query.bindValue( ":paused", state == FileTransferState::Paused ? 1 : 0 );
  query.bindValue( ":held_by", static_cast<int>( held_by ) );
  query.bindValue( ":canceled", static_cast<int>( FileTransferState::Canceled ) );
  query.bindValue( ":updated_at", QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to update file transfer state" << message_id << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::updateFileTransferRejectReason( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
                                                   FileTransferControlPayload::Reason reason )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot record a file transfer's reject reason on a closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "UPDATE file_transfers SET reject_reason = :reason "
                 "WHERE message_uuid = :message_uuid AND peer_uuid = :peer_uuid AND direction = :direction;" );
  query.bindValue( ":reason", static_cast<int>( reason ) );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to record the reject reason of file transfer" << message_id << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::updateFileTransferCheckpoint( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_checkpoint )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot update file transfer checkpoint on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "UPDATE file_transfers SET bytes_checkpoint = :bytes_checkpoint, updated_at = :updated_at WHERE message_uuid = :message_uuid AND peer_uuid = :peer_uuid AND direction = :direction;" );
  query.bindValue( ":bytes_checkpoint", static_cast<qint64>( bytes_checkpoint ) );
  query.bindValue( ":updated_at", QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to update file transfer checkpoint" << message_id << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

namespace
{
/**
 * @brief Builds a FileTransferRecord from the current row of a query selecting the file_transfers columns in the read methods' order -- shared by every one of them.
 *
 * The sealed names and paths that do not open (another place, a modified
 * byte) leave the record's three fields empty, the rest of the row kept.
 */
FileTransferRecord fileTransferRecordFromQuery( const QSqlQuery& query, const DatabaseCipher& cipher )
{
  FileTransferRecord record;
  record.messageId = QUuid( query.value( 0 ).toString() );
  record.peerUuid = QUuid( query.value( 1 ).toString() );
  record.direction = static_cast<FileTransferRecord::Direction>( query.value( 2 ).toInt() );
  const QByteArray names_json = cipher.decrypt( query.value( 3 ).toByteArray(),
                                                fileTransferSealContext( record.messageId, record.peerUuid, query.value( 2 ).toInt() ) );
  const QJsonDocument names = QJsonDocument::fromJson( names_json );
  if( names.isObject() )
  {
    record.localPath = names.object().value( "localPath" ).toString();
    record.fileName = names.object().value( "fileName" ).toString();
    record.sourcePath = names.object().value( "sourcePath" ).toString();
    record.sourceModifiedMsecs = names.object().value( "sourceModifiedMsecs" ).toString().toLongLong();
    // Missing on a row from before they were kept: 0 and empty, not judged (SavedFileIdentity).
    record.savedModifiedMsecs = names.object().value( "savedModifiedMsecs" ).toString().toLongLong();
    record.savedFileId = names.object().value( "savedFileId" ).toString();
  }
  else
  {
    qCWarning( lcDatabase ) << "DatabaseMain could not open the names of file transfer" << record.messageId << "-- kept without them";
  }
  record.contentHash = query.value( 4 ).toByteArray();
  record.fileSize = static_cast<FileSizeType>( query.value( 5 ).toLongLong() );
  record.bytesCheckpoint = static_cast<FileSizeType>( query.value( 6 ).toLongLong() );
  record.state = static_cast<FileTransferState>( query.value( 7 ).toInt() );

  const qint64 updated_at_msecs = query.value( 8 ).toLongLong();
  if( updated_at_msecs != 0 )
    record.updatedAt = QDateTime::fromMSecsSinceEpoch( updated_at_msecs );

  // The kind plus one, 0 for a person's own file. **A kind a later build
  // added is kept as it is**, past NumVaultKinds: this build serves
  // nothing from it, and saving the row again must not turn it into a
  // person's file, whose vault row the start's sweep would then remove.
  const int vault_kind = query.value( 9 ).toInt();
  if( vault_kind > 0 && vault_kind <= 256 )
    record.vaultKind = static_cast<VaultKind>( vault_kind - 1 );
  record.offeredActiveDay = query.value( 10 ).toInt();
  // Range-checked against the wire enum's own sentinel: -1 (none), or a
  // value a newer build wrote that this one does not know, is no reason.
  const int reject_reason = query.value( 11 ).toInt();
  if( reject_reason >= 0 && reject_reason < static_cast<int>( FileTransferControlPayload::Reason::NumReasons ) )
    record.rejectReason = static_cast<FileTransferControlPayload::Reason>( reject_reason );
  const int held_by = query.value( 12 ).toInt();
  if( held_by > 0 && held_by < static_cast<int>( FileTransferHold::NumFileTransferHolds ) )
    record.heldBy = static_cast<FileTransferHold>( held_by );

  return record;
}
}

FileTransferRecord DatabaseMain::loadFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load file transfer on closed database";
    return FileTransferRecord();
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE message_uuid = :message_uuid AND peer_uuid = :peer_uuid AND direction = :direction;"
  );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load file transfer" << message_id << "Error:" << query.lastError().text();
    return FileTransferRecord();
  }

  if( !query.next() )
    return FileTransferRecord();

  return fileTransferRecordFromQuery( query, m_cipher );
}

QList<FileTransferRecord> DatabaseMain::loadActiveFileTransfers()
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load active file transfers on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    // Accepted included alongside the three transfer-in-progress states:
    // a Receive-side offer accepted while the concurrency cap was full
    // has no resident activation closure to survive a restart, so it
    // must be reloaded here too, not just its
    // Requesting/Transferring/Paused counterparts.
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE state IN (:accepted, :requesting, :transferring, :paused) "
    "ORDER BY updated_at, message_uuid, peer_uuid, direction;" // the order the Transfers screen shows, a new one appended after
  );
  query.bindValue( ":accepted", static_cast<int>( FileTransferState::Accepted ) );
  query.bindValue( ":requesting", static_cast<int>( FileTransferState::Requesting ) );
  query.bindValue( ":transferring", static_cast<int>( FileTransferState::Transferring ) );
  query.bindValue( ":paused", static_cast<int>( FileTransferState::Paused ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load active file transfers:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );

  return result_list;
}

QList<FileTransferRecord> DatabaseMain::loadFileTransfersByMessageId( const QUuid& message_id )
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load file transfers by message id on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE message_uuid = :message_uuid;"
  );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load file transfers by message id" << message_id << "Error:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );

  return result_list;
}

QList<FileTransferRecord> DatabaseMain::loadFileTransfersOfChat( VNumber chat_id )
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the file transfers of chat" << chat_id << "on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE message_uuid IN (SELECT message_uuid FROM messages WHERE group_id = :group_id);"
  );
  query.bindValue( ":group_id", static_cast<qint64>( chat_id ) );
  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the file transfers of chat" << chat_id << "Error:" << query.lastError().text();
    return result_list;
  }
  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );
  query.finish();

  // A message held in memory may have no row in messages yet; its
  // transfers may. One with a row was read above with all of its records.
  QSet<QUuid> listed_message_ids;
  for( const FileTransferRecord& record : std::as_const( result_list ) )
    listed_message_ids.insert( record.messageId );
  for( auto it = m_pendingChatMessages.cbegin(); it != m_pendingChatMessages.cend(); ++it )
  {
    if( it.value().groupId() == chat_id && !listed_message_ids.contains( it.key() ) )
      result_list.append( loadFileTransfersByMessageId( it.key() ) );
  }

  return result_list;
}

QList<FileTransferRecord> DatabaseMain::loadCompletedDownloadsFrom( const QUuid& peer_uuid, int max_age_days )
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load completed downloads on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE state = :completed AND direction = :receive AND peer_uuid = :peer_uuid AND updated_at >= :since "
    "ORDER BY updated_at DESC;"
  );
  query.bindValue( ":completed", static_cast<int>( FileTransferState::Completed ) );
  query.bindValue( ":receive", static_cast<int>( FileTransferRecord::Direction::Receive ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":since", QDateTime::currentDateTimeUtc().addDays( -max_age_days ).toMSecsSinceEpoch() ); // the clock updateFileTransferState() stamps with

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load completed downloads from" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) ) << "Error:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );

  return result_list;
}

QList<FileTransferRecord> DatabaseMain::loadPendingIncomingFileOffers()
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load pending incoming file offers on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE state = :offered AND direction = :receive;"
  );
  query.bindValue( ":offered", static_cast<int>( FileTransferState::Offered ) );
  query.bindValue( ":receive", static_cast<int>( FileTransferRecord::Direction::Receive ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load pending incoming file offers:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );

  return result_list;
}

bool DatabaseMain::stampUnstampedOfferedFileTransfers( int today_active_day )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot stamp offered file transfers on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare(
    "UPDATE file_transfers SET offered_active_day = :today "
    "WHERE offered_active_day = 0 AND state = :offered AND direction = :send;"
  );
  query.bindValue( ":today", today_active_day );
  query.bindValue( ":offered", static_cast<int>( FileTransferState::Offered ) );
  query.bindValue( ":send", static_cast<int>( FileTransferRecord::Direction::Send ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to stamp offered file transfers:" << query.lastError().text();
    return false;
  }

  const int stamped_rows = query.numRowsAffected();
  if( stamped_rows > 0 )
    qCDebug( lcDatabase ) << "DatabaseMain stamped" << stamped_rows << "offer(s) with active day" << today_active_day << "-- their count starts now";

  return true;
}

QList<FileTransferRecord> DatabaseMain::loadExpiredOfferedFileTransfers( int today_active_day, int ttl_active_days )
{
  QList<FileTransferRecord> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load expired offered file transfers on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE state = :offered AND direction = :send "
    "AND offered_active_day > 0 AND :today - offered_active_day >= :ttl;"
  );
  query.bindValue( ":offered", static_cast<int>( FileTransferState::Offered ) );
  query.bindValue( ":send", static_cast<int>( FileTransferRecord::Direction::Send ) );
  query.bindValue( ":today", today_active_day );
  query.bindValue( ":ttl", ttl_active_days );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load expired offered file transfers:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
    result_list.append( fileTransferRecordFromQuery( query, m_cipher ) );

  return result_list;
}

bool DatabaseMain::hasAnyFileTransferReferencingContentHash( const QByteArray& content_hash )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot check file transfer content-hash references on closed database";
    return true; // fails closed -- see this method's own doc comment in DatabaseInterface.h
  }

  QSqlQuery query( db );
  query.prepare( "SELECT 1 FROM file_transfers WHERE content_hash = :content_hash LIMIT 1;" );
  query.bindValue( ":content_hash", content_hash );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to check file transfer content-hash references:" << query.lastError().text();
    return true; // fails closed
  }

  return query.next();
}

QByteArray DatabaseMain::settledCreatedCopyHash( const QUuid& message_id, const QList<QUuid>& settled_peer_uuids )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
    return QByteArray();

  QSqlQuery kind_query( db );
  kind_query.prepare( "SELECT content_hash FROM file_transfers WHERE message_uuid = :message AND direction = :send AND vault_kind IN (:reduced, :converted) LIMIT 1;" );
  kind_query.bindValue( ":message", message_id.toString( QUuid::WithoutBraces ) );
  kind_query.bindValue( ":send", static_cast<int>( FileTransferRecord::Direction::Send ) );
  kind_query.bindValue( ":reduced", static_cast<int>( VaultKind::Reduced ) + 1 );
  kind_query.bindValue( ":converted", static_cast<int>( VaultKind::Converted ) + 1 );
  if( !kind_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to read the kind of message" << message_id << ":" << kind_query.lastError().text();
    return QByteArray();
  }
  if( !kind_query.next() )
    return QByteArray(); // not a copy made of an original
  const QByteArray content_hash = kind_query.value( 0 ).toByteArray();

  QSet<QString> settled_peers;
  for( const QUuid& peer_uuid : settled_peer_uuids )
    settled_peers.insert( peer_uuid.toString( QUuid::WithoutBraces ) );
  const QString message = message_id.toString( QUuid::WithoutBraces );

  QSqlQuery rows_query( db );
  rows_query.prepare( "SELECT message_uuid, peer_uuid, state FROM file_transfers WHERE content_hash = :content_hash;" );
  rows_query.bindValue( ":content_hash", content_hash );
  if( !rows_query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to read the rows of a copy:" << rows_query.lastError().text();
    return QByteArray();
  }
  while( rows_query.next() )
  {
    const auto state = static_cast<FileTransferState>( rows_query.value( 2 ).toInt() );
    if( state == FileTransferState::Completed || state == FileTransferState::Rejected )
      continue;
    if( rows_query.value( 0 ).toString() == message && settled_peers.contains( rows_query.value( 1 ).toString() ) )
      continue;
    return QByteArray(); // one still to settle: kept
  }
  return content_hash;
}

FileTransferRecord DatabaseMain::findCompletedFileTransferByContentHash( const QByteArray& content_hash, const QUuid& sender_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot look up file transfer on closed database";
    return FileTransferRecord();
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE content_hash = :content_hash AND state = :completed AND direction = :receive "
    "AND ( :any_sender = 1 OR peer_uuid = :peer_uuid ) ORDER BY updated_at DESC LIMIT 1;"
  );
  query.bindValue( ":content_hash", content_hash );
  query.bindValue( ":any_sender", sender_uuid.isNull() ? 1 : 0 );
  query.bindValue( ":peer_uuid", sender_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":completed", static_cast<int>( FileTransferState::Completed ) );
  query.bindValue( ":receive", static_cast<int>( FileTransferRecord::Direction::Receive ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to look up file transfer by content hash:" << query.lastError().text();
    return FileTransferRecord();
  }

  if( !query.next() )
    return FileTransferRecord();

  return fileTransferRecordFromQuery( query, m_cipher );
}

QList<FileTransferRecord> DatabaseMain::findUnfinishedSendFileTransfersInChatByContentHash( const QByteArray& content_hash, VNumber chat_id )
{
  QList<FileTransferRecord> records;
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot look up file transfers on closed database";
    return records;
  }

  QSqlQuery query( db );
  query.prepare(
    "SELECT message_uuid, peer_uuid, direction, payload, content_hash, file_size, bytes_checkpoint, state, updated_at, vault_kind, offered_active_day, reject_reason, held_by "
    "FROM file_transfers WHERE content_hash = :content_hash AND direction = :send "
    "AND state IN (:offered, :requesting, :transferring, :paused) "
    "AND message_uuid IN (SELECT message_uuid FROM messages WHERE group_id = :chat_id);"
  );
  query.bindValue( ":content_hash", content_hash );
  query.bindValue( ":chat_id", static_cast<qulonglong>( chat_id ) );
  query.bindValue( ":send", static_cast<int>( FileTransferRecord::Direction::Send ) );
  query.bindValue( ":offered", static_cast<int>( FileTransferState::Offered ) );
  query.bindValue( ":requesting", static_cast<int>( FileTransferState::Requesting ) );
  query.bindValue( ":transferring", static_cast<int>( FileTransferState::Transferring ) );
  query.bindValue( ":paused", static_cast<int>( FileTransferState::Paused ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to look up unfinished send file transfers by content hash:" << query.lastError().text();
    return records;
  }

  while( query.next() )
    records.append( fileTransferRecordFromQuery( query, m_cipher ) );
  return records;
}

bool DatabaseMain::removeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove file transfer on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM file_transfers WHERE message_uuid = :message_uuid AND peer_uuid = :peer_uuid AND direction = :direction;" );
  query.bindValue( ":message_uuid", message_id.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":peer_uuid", peer_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":direction", static_cast<int>( direction ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove file transfer" << message_id << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::saveKnownAddress( const KnownAddress& known_address, const KnownAddressRetention& retention, const QDateTime& now )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save known address on closed database";
    return false;
  }

  // **An upsert, not INSERT OR REPLACE**: the same address reached later
  // without a name (the peer dialed us, or discovery found it) must not
  // forget the name it was first reached by, nor a row typed by hand its mark.
  QSqlQuery query( db );
  query.prepare(
    "INSERT INTO known_addresses (user_uuid, host_address, host_port, last_connected_at, host_name, origin) "
    "VALUES (:user_uuid, :host_address, :host_port, :last_connected_at, :host_name, :origin) "
    "ON CONFLICT (user_uuid, host_address, host_port) DO UPDATE SET "
    "last_connected_at = excluded.last_connected_at, "
    "host_name = CASE WHEN excluded.host_name <> '' THEN excluded.host_name ELSE known_addresses.host_name END, "
    "origin = MAX(excluded.origin, known_addresses.origin);"
  );
  query.bindValue( ":user_uuid", known_address.userUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":host_address", known_address.networkAddress.hostAddress().toString() );
  query.bindValue( ":host_port", known_address.networkAddress.hostPort() );
  query.bindValue( ":last_connected_at", known_address.lastConnectedAt.isValid() ? known_address.lastConnectedAt.toMSecsSinceEpoch() : 0 );
  query.bindValue( ":host_name", known_address.hostName.isNull() ? QStringLiteral( "" ) : known_address.hostName ); // a null QString binds as NULL
  query.bindValue( ":origin", static_cast<int>( known_address.origin ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save known address for user" << qPrintable( known_address.userUuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  // The new row may replace an older one of its network, or push the
  // peer past its networks: judged now, while the peer's rows are few.
  bool read_ok = false;
  const QList<KnownAddress> peer_rows = readKnownAddresses( db, known_address.userUuid, &read_ok );
  if( read_ok )
  {
    const int deleted_rows = applyKnownAddressVerdict( db, retention.judge( peer_rows, now ) );
    if( deleted_rows > 0 )
      qCDebug( lcDatabase ) << "DatabaseMain deleted" << deleted_rows << "older known address(es) of user"
                            << qPrintable( known_address.userUuid.toString( QUuid::WithoutBraces ) );
  }

  return true;
}

int DatabaseMain::pruneKnownAddresses( const KnownAddressRetention& retention, const QDateTime& now )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot prune known addresses on closed database";
    return -1;
  }

  bool read_ok = false;
  const QList<KnownAddress> rows = readKnownAddresses( db, QUuid(), &read_ok );
  if( !read_ok )
    return -1;

  const int deleted_rows = applyKnownAddressVerdict( db, retention.judge( rows, now ) );
  qCDebug( lcDatabase ) << "DatabaseMain pruned the known addresses:" << deleted_rows << "of" << rows.size() << "row(s) deleted";
  return deleted_rows;
}

bool DatabaseMain::deleteKnownAddresses( const QList<KnownAddress>& rows )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot delete known addresses on closed database";
    return false;
  }

  KnownAddressRetention::Verdict verdict;
  verdict.removed = rows;
  const int deleted_rows = applyKnownAddressVerdict( db, verdict );
  qCDebug( lcDatabase ) << "DatabaseMain deleted" << deleted_rows << "known address(es) no longer wanted";
  return deleted_rows >= 0;
}

QList<KnownAddress> DatabaseMain::loadKnownAddresses()
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load known addresses on closed database";
    return QList<KnownAddress>();
  }

  bool read_ok = false;
  return readKnownAddresses( db, QUuid(), &read_ok );
}

bool DatabaseMain::saveBlockedUser( const BlockedUser& blocked_user )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save blocked user on closed database";
    return false;
  }

  QJsonObject names;
  names[ "displayName" ] = blocked_user.displayName;
  names[ "firstName" ] = blocked_user.firstName;
  names[ "lastName" ] = blocked_user.lastName;
  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( names ).toJson( QJsonDocument::Compact ),
                                                       uuidSealContext( QLatin1StringView( "blocked_users" ), blocked_user.userUuid ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt blocked user" << qPrintable( blocked_user.userUuid.toString( QUuid::WithoutBraces ) ) << "-- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO blocked_users (user_uuid, blocked_at, payload) VALUES (:user_uuid, :blocked_at, :payload) ON CONFLICT(user_uuid) DO UPDATE SET blocked_at = excluded.blocked_at, payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":user_uuid", blocked_user.userUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":blocked_at", blocked_user.blockedAt.isValid() ? blocked_user.blockedAt.toMSecsSinceEpoch() : 0 );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save blocked user" << qPrintable( blocked_user.userUuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::removeBlockedUser( const QUuid& user_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove blocked user on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM blocked_users WHERE user_uuid = :user_uuid;" );
  query.bindValue( ":user_uuid", user_uuid.toString( QUuid::WithoutBraces ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove blocked user" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

QList<BlockedUser> DatabaseMain::loadBlockedUsers()
{
  QList<BlockedUser> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load blocked users on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT user_uuid, blocked_at, payload FROM blocked_users;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load blocked users:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    BlockedUser blocked_user;
    blocked_user.userUuid = QUuid( query.value( 0 ).toString() );
    // Names that do not open leave the block in force, nameless.
    const QJsonDocument names = decryptPayloadToJson( query.value( 2 ).toByteArray(), uuidSealContext( QLatin1StringView( "blocked_users" ), blocked_user.userUuid ) );
    if( names.isObject() )
    {
      blocked_user.displayName = names.object().value( "displayName" ).toString();
      blocked_user.firstName = names.object().value( "firstName" ).toString();
      blocked_user.lastName = names.object().value( "lastName" ).toString();
    }

    const qint64 blocked_at_msecs = query.value( 1 ).toLongLong();
    if( blocked_at_msecs != 0 )
      blocked_user.blockedAt = QDateTime::fromMSecsSinceEpoch( blocked_at_msecs );

    result_list.append( blocked_user );
  }

  return result_list;
}

bool DatabaseMain::saveGroupAcceptance( const GroupAcceptance& acceptance )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save group acceptance on closed database";
    return false;
  }

  if( !acceptance.isValid() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refuses to save a group acceptance with no group or invitation id";
    return false;
  }

  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( acceptance.toJsonObject() ).toJson( QJsonDocument::Compact ),
                                                       uuidSealContext( QLatin1StringView( "group_acceptances" ), acceptance.groupUuid ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt a group acceptance -- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO group_acceptances (group_uuid, payload) VALUES (:group_uuid, :payload) ON CONFLICT(group_uuid) DO UPDATE SET payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":group_uuid", acceptance.groupUuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save group acceptance" << qPrintable( acceptance.groupUuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

bool DatabaseMain::removeGroupAcceptance( const QUuid& group_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove group acceptance on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM group_acceptances WHERE group_uuid = :group_uuid;" );
  query.bindValue( ":group_uuid", group_uuid.toString( QUuid::WithoutBraces ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove group acceptance" << qPrintable( group_uuid.toString( QUuid::WithoutBraces ) )
                             << "Error:" << query.lastError().text();
    return false;
  }

  return true;
}

QList<GroupAcceptance> DatabaseMain::loadGroupAcceptances()
{
  QList<GroupAcceptance> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load group acceptances on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT group_uuid, payload FROM group_acceptances;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load group acceptances:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 1 ).toByteArray(), uuidSealContext( QLatin1StringView( "group_acceptances" ), QUuid( query.value( 0 ).toString() ) ) );
    if( !json_doc.isObject() )
      continue;

    const GroupAcceptance acceptance = GroupAcceptance::fromJsonObject( json_doc.object() );
    if( !acceptance.isValid() || acceptance.groupUuid != QUuid( query.value( 0 ).toString() ) )
      continue;

    result_list.append( acceptance );
  }

  return result_list;
}

DatabaseFlushResult DatabaseMain::reevaluateDiskSpaceAndFlushPendingWrites()
{
  DatabaseFlushResult result;

  const bool was_degraded = m_dbWritesDegraded;
  const bool now_degraded = updateDegradedTierAndCheck();

  result.writesHeld = now_degraded;

  if( now_degraded )
  {
    result.justEnteredDegradedMode = !was_degraded;
    return result; // still can't write -- nothing to flush
  }

  result.justRecovered = was_degraded;

  // Users/groups: no cap, no ordering to preserve -- just retry every one
  // still pending, dropping it from the queue on success.
  for( auto it = m_pendingUsers.begin(); it != m_pendingUsers.end(); )
  {
    if( rawSaveUser( it.value() ) )
      it = m_pendingUsers.erase( it );
    else
      ++it;
  }

  for( auto it = m_pendingGroups.begin(); it != m_pendingGroups.end(); )
  {
    if( rawSaveGroup( it.value() ) )
      it = m_pendingGroups.erase( it );
    else
      ++it;
  }

  for( auto it = m_pendingChatDrafts.begin(); it != m_pendingChatDrafts.end(); )
  {
    if( rawSaveChatDraft( it.value() ) )
      it = m_pendingChatDrafts.erase( it );
    else
      ++it;
  }

  // The presets first, then their order: a preset added while held must
  // have its row before the order can place it.
  for( auto it = m_pendingPresetMessages.begin(); it != m_pendingPresetMessages.end(); )
  {
    if( rawSavePresetMessage( it.value().first, it.value().second ) )
      it = m_pendingPresetMessages.erase( it );
    else
      ++it;
  }
  if( m_pendingPresetMessageOrder.has_value() && rawSavePresetMessageOrder( *m_pendingPresetMessageOrder ) )
    m_pendingPresetMessageOrder.reset();

  // Chat messages, in the order they came: also reports every flushed
  // message back (full object, current state -- it may have been marked
  // Read locally while still only in memory).
  const QList<QUuid> held_order = m_pendingChatMessageOrder;
  for( const QUuid& message_uuid : held_order )
  {
    const ChatMessage held = m_pendingChatMessages.value( message_uuid );
    const ChatMessageSaveOutcome outcome = rawSaveChatMessage( held, 0 ); // its pairs start waiting at the next sweep's today
    if( outcome.assignedId == ID_INVALID )
      continue; // a genuine write failure this pass -- stays queued for the next sweep

    ChatMessage flushed = held;
    flushed.setId( outcome.assignedId );
    result.flushedChatMessages.append( flushed );
    m_pendingChatMessages.remove( message_uuid );
    m_pendingChatMessageOrder.removeOne( message_uuid );
  }

  // Then the changes to stored messages, in order; one that fails stops
  // the replay there, so none overtakes another at the next sweep.
  while( !m_heldOperations.isEmpty() )
  {
    if( !applyOperation( m_heldOperations.first() ) )
      break;
    m_heldOperations.removeFirst();
  }

  return result;
}

bool DatabaseMain::isWriteDegraded() const
{
  return m_dbWritesDegraded;
}

bool DatabaseMain::savePluginOutboxEntry( const PluginOutboxEntry& entry )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save a plugin outbox entry on closed database";
    return false;
  }

  if( !entry.isValid() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refuses to save a plugin outbox entry with no session, recipient or sequence";
    return false;
  }

  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( entry.toJsonObject() ).toJson( QJsonDocument::Compact ),
                                                       pluginOutboxSealContext( entry.sessionId, entry.recipientId, entry.sequence ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt a plugin outbox entry -- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO plugin_outbox (session_uuid, recipient_uuid, sequence, payload) VALUES (:session_uuid, :recipient_uuid, :sequence, :payload) ON CONFLICT(session_uuid, recipient_uuid, sequence) DO UPDATE SET payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":session_uuid", entry.sessionId.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":recipient_uuid", entry.recipientId.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":sequence", static_cast<qint64>( entry.sequence ) );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save a plugin outbox entry:" << query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::removePluginOutboxEntry( const QUuid& session_uuid, const QUuid& recipient_uuid, quint32 sequence )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove a plugin outbox entry on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM plugin_outbox WHERE session_uuid = :session_uuid AND recipient_uuid = :recipient_uuid AND sequence = :sequence;" );
  query.bindValue( ":session_uuid", session_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":recipient_uuid", recipient_uuid.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":sequence", static_cast<qint64>( sequence ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove a plugin outbox entry:" << query.lastError().text();
    return false;
  }
  return true;
}

QList<PluginOutboxEntry> DatabaseMain::loadPluginOutbox()
{
  QList<PluginOutboxEntry> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the plugin outbox on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT session_uuid, recipient_uuid, sequence, payload FROM plugin_outbox ORDER BY sequence;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the plugin outbox:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 3 ).toByteArray(), pluginOutboxSealContext( QUuid( query.value( 0 ).toString() ), QUuid( query.value( 1 ).toString() ), query.value( 2 ).toLongLong() ) );
    if( !json_doc.isObject() )
      continue;

    const PluginOutboxEntry entry = PluginOutboxEntry::fromJsonObject( json_doc.object() );
    if( !entry.isValid() || entry.sessionId != QUuid( query.value( 0 ).toString() ) )
      continue;

    result_list.append( entry );
  }

  return result_list;
}

bool DatabaseMain::savePluginSession( const PluginSession& session )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save a plugin session on closed database";
    return false;
  }

  if( !session.isValid() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refuses to save a plugin session with no uuid or plugin";
    return false;
  }

  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( session.toJsonObject() ).toJson( QJsonDocument::Compact ),
                                                       uuidSealContext( QLatin1StringView( "plugin_sessions" ), session.sessionId ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt a plugin session -- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO plugin_sessions (session_uuid, payload) VALUES (:session_uuid, :payload) ON CONFLICT(session_uuid) DO UPDATE SET payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":session_uuid", session.sessionId.toString( QUuid::WithoutBraces ) );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save a plugin session:" << query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::removePluginSession( const QUuid& session_uuid )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove a plugin session on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM plugin_sessions WHERE session_uuid = :session_uuid;" );
  query.bindValue( ":session_uuid", session_uuid.toString( QUuid::WithoutBraces ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove a plugin session:" << query.lastError().text();
    return false;
  }
  return true;
}

QList<PluginSession> DatabaseMain::loadPluginSessions()
{
  QList<PluginSession> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the plugin sessions on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT session_uuid, payload FROM plugin_sessions;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the plugin sessions:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 1 ).toByteArray(), uuidSealContext( QLatin1StringView( "plugin_sessions" ), QUuid( query.value( 0 ).toString() ) ) );
    if( !json_doc.isObject() )
      continue;

    const PluginSession session = PluginSession::fromJsonObject( json_doc.object() );
    if( !session.isValid() || session.sessionId != QUuid( query.value( 0 ).toString() ) )
      continue;

    result_list.append( session );
  }

  return result_list;
}

bool DatabaseMain::rawSaveChatDraft( const ChatDraft& draft )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save a chat draft on closed database";
    return false;
  }

  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( draft.toJsonObject() ).toJson( QJsonDocument::Compact ), tableSealContext( QLatin1StringView( "chat_drafts" ) ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt the draft of chat" << draft.chatId << "-- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO chat_drafts (group_id, updated_at, payload) VALUES (:group_id, :updated_at, :payload) ON CONFLICT(group_id) DO UPDATE SET updated_at = excluded.updated_at, payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":group_id", static_cast<qulonglong>( draft.chatId ) );
  query.bindValue( ":updated_at", draft.updatedAt.isValid() ? draft.updatedAt.toMSecsSinceEpoch() : 0 );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save the draft of chat" << draft.chatId << "Error:" << query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::saveChatDraft( const ChatDraft& draft )
{
  if( draft.chatId == ID_INVALID || draft.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refuses to save a chat draft with no chat or no text";
    return false;
  }

  if( updateDegradedTierAndCheck() )
  {
    m_pendingChatDrafts.insert( draft.chatId, draft );
    return false;
  }

  const bool saved = rawSaveChatDraft( draft );
  if( saved )
    m_pendingChatDrafts.remove( draft.chatId ); // a previously-deferred copy is now genuinely durable

  return saved;
}

bool DatabaseMain::deleteChatDraft( VNumber chat_id )
{
  // A held copy goes first, so a flush can never write back a draft that
  // was cleared while the disk was full.
  m_pendingChatDrafts.remove( chat_id );

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot delete a chat draft on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM chat_drafts WHERE group_id = :group_id;" );
  query.bindValue( ":group_id", static_cast<qulonglong>( chat_id ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to delete the draft of chat" << chat_id << "Error:" << query.lastError().text();
    return false;
  }
  return true;
}

QList<ChatDraft> DatabaseMain::loadChatDrafts()
{
  QList<ChatDraft> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the chat drafts on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT group_id, updated_at, payload FROM chat_drafts;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the chat drafts:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 2 ).toByteArray(), tableSealContext( QLatin1StringView( "chat_drafts" ) ) );
    if( !json_doc.isObject() )
      continue;

    ChatDraft draft = ChatDraft::fromJsonObject( json_doc.object() );
    draft.chatId = static_cast<VNumber>( query.value( 0 ).toULongLong() );
    const qint64 updated_at_msecs = query.value( 1 ).toLongLong();
    if( updated_at_msecs != 0 )
      draft.updatedAt = QDateTime::fromMSecsSinceEpoch( updated_at_msecs );
    if( draft.chatId == ID_INVALID || draft.isEmpty() )
      continue;

    result_list.append( draft );
  }

  return result_list;
}

bool DatabaseMain::rawSavePresetMessage( const PresetMessage& preset, int position )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save a preset message on closed database";
    return false;
  }

  const QByteArray encrypted_payload = encryptPayload( QJsonDocument( preset.toJsonObject() ).toJson( QJsonDocument::Compact ), tableSealContext( QLatin1StringView( "preset_messages" ) ) );
  if( encrypted_payload.isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to encrypt the preset message" << preset.id << "-- not saving it";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "INSERT INTO preset_messages (id, position, payload) VALUES (:id, :position, :payload) ON CONFLICT(id) DO UPDATE SET position = excluded.position, payload = excluded.payload;" ); // an upsert: a later build's column keeps its value
  query.bindValue( ":id", static_cast<qulonglong>( preset.id ) );
  query.bindValue( ":position", position );
  query.bindValue( ":payload", encrypted_payload );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to save the preset message" << preset.id << "Error:" << query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::savePresetMessage( const PresetMessage& preset, int position )
{
  if( preset.id == ID_INVALID || preset.text.trimmed().isEmpty() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain refuses to save a preset message with no id or no text";
    return false;
  }

  if( updateDegradedTierAndCheck() )
  {
    m_pendingPresetMessages.insert( preset.id, { preset, position } );
    return false;
  }

  const bool saved = rawSavePresetMessage( preset, position );
  if( saved )
    m_pendingPresetMessages.remove( preset.id ); // a previously-deferred copy is now genuinely durable

  return saved;
}

bool DatabaseMain::removePresetMessage( VNumber id )
{
  // A held copy goes first, so a flush can never write back a preset that
  // was removed while the disk was full.
  m_pendingPresetMessages.remove( id );

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot remove a preset message on closed database";
    return false;
  }

  QSqlQuery query( db );
  query.prepare( "DELETE FROM preset_messages WHERE id = :id;" );
  query.bindValue( ":id", static_cast<qulonglong>( id ) );

  if( !query.exec() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to remove the preset message" << id << "Error:" << query.lastError().text();
    return false;
  }
  return true;
}

bool DatabaseMain::rawSavePresetMessageOrder( const QList<VNumber>& ids )
{
  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot save the order of the preset messages on closed database";
    return false;
  }

  DatabaseSavepoint savepoint( db.connectionName(), c_presetMessageOrderSavepointName );
  if( !savepoint.isOpen() )
    return false;

  QSqlQuery query( db );
  query.prepare( "UPDATE preset_messages SET position = :position WHERE id = :id;" );
  for( int position = 0; position < ids.size(); ++position )
  {
    query.bindValue( ":position", position );
    query.bindValue( ":id", static_cast<qulonglong>( ids.at( position ) ) );
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "DatabaseMain failed to save the order of the preset messages:" << query.lastError().text();
      return false; // the savepoint rolls every position back
    }
  }
  return savepoint.release();
}

bool DatabaseMain::savePresetMessageOrder( const QList<VNumber>& ids )
{
  if( updateDegradedTierAndCheck() )
  {
    m_pendingPresetMessageOrder = ids;
    return false;
  }

  const bool saved = rawSavePresetMessageOrder( ids );
  if( saved )
    m_pendingPresetMessageOrder.reset(); // the latest order is durable: an older one held is moot

  return saved;
}

QList<PresetMessage> DatabaseMain::loadPresetMessages()
{
  QList<PresetMessage> result_list;

  QSqlDatabase db = m_connection.database();
  if( !db.isOpen() )
  {
    qCWarning( lcDatabase ) << "DatabaseMain cannot load the preset messages on closed database";
    return result_list;
  }

  QSqlQuery query( db );
  if( !query.exec( "SELECT id, payload FROM preset_messages ORDER BY position, id;" ) )
  {
    qCWarning( lcDatabase ) << "DatabaseMain failed to load the preset messages:" << query.lastError().text();
    return result_list;
  }

  while( query.next() )
  {
    const QJsonDocument json_doc = decryptPayloadToJson( query.value( 1 ).toByteArray(), tableSealContext( QLatin1StringView( "preset_messages" ) ) );
    if( !json_doc.isObject() )
      continue;

    PresetMessage preset = PresetMessage::fromJsonObject( json_doc.object() );
    preset.id = static_cast<VNumber>( query.value( 0 ).toULongLong() );
    if( preset.id == ID_INVALID || preset.text.trimmed().isEmpty() )
      continue;

    result_list.append( preset );
  }

  return result_list;
}
