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

#include "ChatHistorySearch.h"
#include "ChatFactsSource.h"
#include "ChatMessage.h"
#include "DatabaseMain.h"
#include "Log.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>

#include <algorithm>

ChatHistorySearch::ChatHistorySearch( const ChatHistorySearchInput& input )
  : m_input( input ),
    m_connection( QStringLiteral( "MMSQL-Search" ) )
{
}

void ChatHistorySearch::search( QPromise<QList<QUuid>>& promise, const ChatHistorySearchInput& input )
{
  ChatHistorySearch history_search( input );
  history_search.run( promise );
  input.resultsHanded.release(); // the last way back, whichever way the run ended: the watcher goes after it
}

void ChatHistorySearch::run( QPromise<QList<QUuid>>& promise )
{
  m_rowsRead = 0;
  if( !m_input.search.isValid() || m_input.chatId == ID_INVALID || m_input.batchRows <= 0 )
    return;

  QElapsedTimer elapsed;
  elapsed.start();
  if( !m_connection.openForReading( m_input.databasePath ) )
  {
    qCWarning( lcDatabase ) << "ChatHistorySearch could not open the database to search chat" << m_input.chatId;
    return;
  }

  if( DatabaseMain::keyReaderCipher( m_connection, m_input.password, m_cipher ) )
    scan( promise );
  else
    qCWarning( lcDatabase ) << "ChatHistorySearch could not key its cipher to search chat" << m_input.chatId;

  m_connection.close();
  m_cipher.clearKey();
  qCDebug( lcDatabase ) << "ChatHistorySearch read" << m_rowsRead << "row(s) of chat" << m_input.chatId << "in" << elapsed.elapsed() << "ms"
                        << ( promise.isCanceled() ? "(cancelled)" : "" );
}

bool ChatHistorySearch::matches( const ChatMessage& message, const ChatTextSearch& search, const VNumberSet& sender_ids )
{
  if( !search.isValid() || message.isDeleted() )
    return false;
  if( sender_ids.contains( message.senderId() ) )
    return true;

  const ChatMessageAttachment& attachment = message.attachment();
  if( search.matchesMessage( message.text(), attachment.isVoiceMessage ? QStringView() : QStringView( attachment.fileName ) ) )
    return true;
  // A poll's answers are its words too.
  return message.isPoll() && std::ranges::any_of( message.poll().answers(), [ &search ]( const QString& answer ) { return search.matches( answer ); } );
}

void ChatHistorySearch::scan( QPromise<QList<QUuid>>& promise )
{
  QSqlDatabase db = m_connection.database();
  bool has_cursor = false;
  qint64 cursor_timestamp = 0;
  qulonglong cursor_id = 0;
  if( m_input.beforeMessageId != ID_INVALID )
  {
    QSqlQuery cursor_query( db );
    cursor_query.prepare( QStringLiteral( "SELECT timestamp FROM messages WHERE id = :id AND group_id = :group_id;" ) );
    cursor_query.bindValue( QStringLiteral( ":id" ), static_cast<qulonglong>( m_input.beforeMessageId ) );
    cursor_query.bindValue( QStringLiteral( ":group_id" ), static_cast<qulonglong>( m_input.chatId ) );
    if( !cursor_query.exec() || !cursor_query.next() )
    {
      qCWarning( lcDatabase ) << "ChatHistorySearch cannot search chat" << m_input.chatId << "before message id" << m_input.beforeMessageId << "-- not a message of that chat";
      return;
    }
    has_cursor = true;
    cursor_timestamp = cursor_query.value( 0 ).toLongLong();
    cursor_id = static_cast<qulonglong>( m_input.beforeMessageId );
  }

  // **One statement per batch, resumed at the last row read**: between two
  // batches the read holds no lock. Under a rollback journal (a network
  // volume) a reader's lock holds the writer's commit up: a statement held
  // across a whole long history would make a write wait the whole read.
  // The page index's own order, as a row value: one range per batch, never a scan from the newest row.
  QList<QUuid> found;
  for( ;; )
  {
    QSqlQuery query( db );
    query.setForwardOnly( true );
    query.prepare( has_cursor ? QStringLiteral( "SELECT message_uuid, sender_id, payload, timestamp, id FROM messages WHERE group_id = :group_id AND deleted_at = 0 "
                                                "AND (timestamp, id) < (:timestamp, :id) ORDER BY timestamp DESC, id DESC LIMIT :rows;" )
                              : QStringLiteral( "SELECT message_uuid, sender_id, payload, timestamp, id FROM messages WHERE group_id = :group_id AND deleted_at = 0 "
                                                "ORDER BY timestamp DESC, id DESC LIMIT :rows;" ) );
    query.bindValue( QStringLiteral( ":group_id" ), static_cast<qulonglong>( m_input.chatId ) );
    query.bindValue( QStringLiteral( ":rows" ), m_input.batchRows );
    if( has_cursor )
    {
      query.bindValue( QStringLiteral( ":timestamp" ), cursor_timestamp );
      query.bindValue( QStringLiteral( ":id" ), cursor_id );
    }
    if( !query.exec() )
    {
      qCWarning( lcDatabase ) << "ChatHistorySearch failed to read chat" << m_input.chatId << ":" << query.lastError().text();
      return;
    }

    int rows_in_batch = 0;
    while( !promise.isCanceled() && query.next() )
    {
      ++m_rowsRead;
      ++rows_in_batch;
      const VNumber sender_id = static_cast<VNumber>( query.value( 1 ).toULongLong() );
      const QUuid message_uuid( query.value( 0 ).toString() );
      cursor_timestamp = query.value( 3 ).toLongLong();
      cursor_id = query.value( 4 ).toULongLong();
      has_cursor = true;
      if( m_input.senderIds.contains( sender_id )
          || payloadMatches( query.value( 2 ).toByteArray(), DatabaseSealContext::forMessage( message_uuid, m_input.chatId, sender_id, cursor_timestamp ) ) )
        found.append( message_uuid );
    }
    query.finish();
    if( promise.isCanceled() )
      return;

    if( rows_in_batch < m_input.batchRows )
      break; // the rows ran out
    if( !found.isEmpty() )
    {
      promise.addResult( found );
      m_input.resultsHanded.release(); // this batch's way back: resultReadyAt() reads it
      found.clear();
    }
    // QFuture's own pause point, nothing when no pause was asked: a suspended search waits here, between two batches, holding no lock.
    promise.suspendIfRequested();
  }

  if( !found.isEmpty() )
    promise.addResult( found );
}

bool ChatHistorySearch::payloadMatches( const QByteArray& encrypted_payload, const DatabaseSealContext& context ) const
{
  const QByteArray plaintext_json = m_cipher.decrypt( encrypted_payload, context );
  if( plaintext_json.isNull() )
    return false;

  const QJsonDocument json_doc = QJsonDocument::fromJson( plaintext_json );
  if( !json_doc.isObject() )
    return false;

  // The payload's keys stay ChatMessage's: read through it, never by name here.
  ChatMessage message;
  message.fromJsonObject( json_doc.object() );
  return matches( message, m_input.search, VNumberSet() );
}

VNumberSet ChatHistorySearch::senderIds( VNumber chat_id, const ChatTextSearch& search, const ChatFactsSource& facts )
{
  VNumberSet sender_ids;
  const Group group = facts.findGroup( chat_id );
  const bool is_group_chat = chat_id == ID_DEFAULT_CHAT || ( group.isValid() && group.groupType() == Group::CustomGroup );
  if( !search.isValid() || !is_group_chat )
    return sender_ids; // a private chat: the one name there is the peer's

  if( search.matches( facts.localUser().profile().displayName() ) )
    sender_ids.add( ID_LOCAL_USER );
  for( const User& user : facts.remoteUsers() )
  {
    if( search.matches( user.profile().displayName() ) )
      sender_ids.add( user.id() );
  }
  return sender_ids;
}
