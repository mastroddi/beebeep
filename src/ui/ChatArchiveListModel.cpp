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

#include "ChatArchiveListModel.h"
#include "ChatArchiveLinkedChat.h"
#include "CoreClient.h"

ChatArchiveListModel::ChatArchiveListModel( CoreClient& core_client, QObject* parent )
 : QAbstractListModel( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "ChatArchiveListModel" ) );
  connect( &m_coreClient, &CoreClient::chatArchivesChanged, this, &ChatArchiveListModel::reload );
  // A link resolves once its user or group is known here.
  connect( &m_coreClient, &CoreClient::savedDataLoaded, this, &ChatArchiveListModel::refreshLinks );
  connect( &m_coreClient, &CoreClient::userUpdated, this, &ChatArchiveListModel::refreshLinks );
  connect( &m_coreClient, &CoreClient::pictureApplied, this, &ChatArchiveListModel::refreshLinks ); // the users met inside a hold
  connect( &m_coreClient, &CoreClient::userRemoved, this, &ChatArchiveListModel::refreshLinks );
  connect( &m_coreClient, &CoreClient::groupUpdated, this, &ChatArchiveListModel::refreshLinks );
  connect( &m_coreClient, &CoreClient::groupJoined, this, &ChatArchiveListModel::refreshLinks );
  reload();
}

int ChatArchiveListModel::rowCount( const QModelIndex& parent ) const
{
  return parent.isValid() ? 0 : count();
}

QVariant ChatArchiveListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= count() )
    return QVariant();

  const ChatArchive& archive = m_archives.at( index.row() );
  switch( role )
  {
  case ArchiveIdRole:
    return archive.id.toString( QUuid::WithoutBraces );
  case Qt::DisplayRole:
  case TitleRole:
    return titleOf( archive );
  case EntryCountRole:
    return archive.entryCount;
  case FirstAtRole:
    return archive.firstAt;
  case LastAtRole:
    return archive.lastAt;
  case LinkKindRole:
    return static_cast<int>( archive.linkKind );
  case LinkedChatIdRole:
    return QVariant::fromValue( m_linkedChatIds.value( index.row(), ID_INVALID ) );
  default:
    return QVariant();
  }
}

QHash<int, QByteArray> ChatArchiveListModel::roleNames() const
{
  return { { ArchiveIdRole, "archiveId" },     { TitleRole, "title" },       { EntryCountRole, "entryCount" },
           { FirstAtRole, "firstAt" },         { LastAtRole, "lastAt" },     { LinkKindRole, "linkKind" },
           { LinkedChatIdRole, "linkedChatId" } };
}

QVariantMap ChatArchiveListModel::archiveForChat( VNumber chat_id ) const
{
  if( chat_id == ID_INVALID )
    return {};
  int latest = -1;
  for( int row = 0; row < count(); ++row )
  {
    if( m_linkedChatIds.value( row, ID_INVALID ) == chat_id && ( latest < 0 || m_archives.at( latest ).lastAt < m_archives.at( row ).lastAt ) )
      latest = row;
  }
  return latest < 0 ? QVariantMap() : toMap( latest );
}

QVariantMap ChatArchiveListModel::archiveAsMap( const QString& archive_id ) const
{
  const QUuid id = QUuid::fromString( archive_id );
  for( int row = 0; row < count(); ++row )
  {
    if( m_archives.at( row ).id == id )
      return toMap( row );
  }
  return {};
}

QString ChatArchiveListModel::archiveIdOf( const QString& title ) const
{
  for( const ChatArchive& archive : m_archives )
  {
    if( archive.title == title )
      return archive.id.toString( QUuid::WithoutBraces );
  }
  return QString();
}

void ChatArchiveListModel::remove( const QString& archive_id )
{
  const QUuid id = QUuid::fromString( archive_id );
  if( !id.isNull() )
    m_coreClient.removeChatArchive( id );
}

void ChatArchiveListModel::reload()
{
  const int old_count = count();
  beginResetModel();
  m_archives = m_coreClient.state().app().chatArchives();
  m_linkedChatIds.clear();
  for( const ChatArchive& archive : std::as_const( m_archives ) )
    m_linkedChatIds.append( linkedChatIdOf( archive ) );
  endResetModel();

  ++m_revision;
  emit revisionChanged();
  if( count() != old_count )
    emit countChanged();
}

void ChatArchiveListModel::refreshLinks()
{
  bool changed = false;
  for( int row = 0; row < count(); ++row )
  {
    const VNumber chat_id = linkedChatIdOf( m_archives.at( row ) );
    if( chat_id == m_linkedChatIds.at( row ) )
      continue;
    m_linkedChatIds[ row ] = chat_id;
    emit dataChanged( index( row ), index( row ), { LinkedChatIdRole } );
    changed = true;
  }
  if( !changed )
    return;
  ++m_revision;
  emit revisionChanged();
}

QString ChatArchiveListModel::titleOf( const ChatArchive& archive ) const
{
  // The old key of the chat with everyone ("* BeeBEEP Chat *") is that chat's name here.
  if( archive.linkKind == ChatArchive::LinkKind::Everyone )
    return m_coreClient.state().users().defaultGroup().name();
  return archive.title;
}

VNumber ChatArchiveListModel::linkedChatIdOf( const ChatArchive& archive ) const
{
  const CoreStateUsers& users = m_coreClient.state().users();
  return ChatArchiveLinkedChat::chatId( archive, users, users );
}

QVariantMap ChatArchiveListModel::toMap( int row ) const
{
  const ChatArchive& archive = m_archives.at( row );
  return { { QStringLiteral( "archiveId" ), archive.id.toString( QUuid::WithoutBraces ) },
           { QStringLiteral( "title" ), titleOf( archive ) },
           { QStringLiteral( "entryCount" ), archive.entryCount },
           { QStringLiteral( "firstAt" ), archive.firstAt },
           { QStringLiteral( "lastAt" ), archive.lastAt },
           { QStringLiteral( "linkKind" ), static_cast<int>( archive.linkKind ) },
           { QStringLiteral( "linkedChatId" ), QVariant::fromValue( m_linkedChatIds.value( row, ID_INVALID ) ) } };
}
