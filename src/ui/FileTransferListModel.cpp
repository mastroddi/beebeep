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

#include "FileTransferListModel.h"

#include "CoreClient.h"

#include <algorithm>

FileTransferListModel::FileTransferListModel( CoreClient& core_client, QObject* parent )
 : QAbstractListModel( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "FileTransferListModel" ) );

  connect( &m_coreClient, &CoreClient::fileTransferListLoaded, this, &FileTransferListModel::onFileTransferListLoaded );

  connect( &m_coreClient, &CoreClient::fileTransferRecordChanged, this, [ this ]( const FileTransferRecord& record )
  {
    noteLive( record.messageId, record.peerUuid );
    upsertOrRemoveRecord( record );
  } );

  connect( &m_coreClient, &CoreClient::fileTransferStateChanged, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by )
  {
    noteLive( message_id, peer_uuid );
    const int row = rowForKey( message_id, peer_uuid );
    FileTransferRecord record = ( row >= 0 ) ? m_records.at( row ) : FileTransferRecord();
    record.messageId = message_id;
    record.peerUuid = peer_uuid;
    record.direction = direction;
    record.state = state;
    record.heldBy = state == FileTransferState::Paused ? ( held_by != FileTransferHold::None ? held_by : record.heldBy ) : FileTransferHold::None;
    upsertOrRemoveRecord( record );
  } );

  connect( &m_coreClient, &CoreClient::fileTransferProgress, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction, FileSizeType bytes_transferred, FileSizeType total_bytes )
  {
    noteLive( message_id, peer_uuid );
    const int row = rowForKey( message_id, peer_uuid );
    if( row < 0 )
      return; // progress for a row this model never tracked (e.g. arrived before its own fileTransferRecordChanged()) -- the imminent RecordChanged/StateChanged will create it with a fresh byte count anyway

    FileTransferRecord record = m_records.at( row );
    record.bytesCheckpoint = bytes_transferred;
    record.fileSize = total_bytes;
    upsertOrRemoveRecord( record );
  } );

  connect( &m_coreClient, &CoreClient::fileTransferRecordRemoved, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction )
  {
    noteLive( message_id, peer_uuid );
    removeRow( message_id, peer_uuid );
  } );

  connect( &m_coreClient, &CoreClient::pictureApplied, this, &FileTransferListModel::catchUp );

  // The id comes back with the asking turn, before the list it names: that is a later turn.
  m_coreClient.requestFileTransfers( this, [ this ]( const QUuid& request_id ) { m_pendingListRequestId = request_id; } );
}

int FileTransferListModel::rowCount( const QModelIndex& parent ) const
{
  if( parent.isValid() )
    return 0;

  return m_records.size();
}

QVariant FileTransferListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_records.size() )
    return QVariant();

  const FileTransferRecord& record = m_records.at( index.row() );

  switch( role )
  {
  case MessageIdRole:         return record.messageId;
  case PeerUuidRole:          return record.peerUuid;
  case DirectionRole:         return static_cast<int>( record.direction );
  case FileNameRole:          return record.fileName;
  case FileSizeRole:          return static_cast<qlonglong>( record.fileSize );
  case BytesTransferredRole:  return static_cast<qlonglong>( record.bytesCheckpoint );
  case StateRole:             return static_cast<int>( record.state );
  case HeldByOtherRole:       return record.heldBy == FileTransferHold::OtherPerson;
  case PeerDisplayNameRole:   return m_coreClient.state().users().findUserByUuid( record.peerUuid ).profile().displayName();
  default:                    return QVariant();
  }
}

QHash<int, QByteArray> FileTransferListModel::roleNames() const
{
  return {
    { MessageIdRole, "messageId" },
    { PeerUuidRole, "peerUuid" },
    { DirectionRole, "direction" },
    { FileNameRole, "fileName" },
    { FileSizeRole, "fileSize" },
    { BytesTransferredRole, "bytesTransferred" },
    { StateRole, "state" },
    { HeldByOtherRole, "heldByOther" },
    { PeerDisplayNameRole, "peerDisplayName" },
  };
}

void FileTransferListModel::onFileTransferListLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records )
{
  if( m_catchUpRequestIds.remove( request_id ) )
  {
    for( const FileTransferRecord& record : records )
    {
      if( !m_liveSinceCatchUp.contains( { record.messageId, record.peerUuid } ) )
        upsertOrRemoveRecord( record );
    }
    if( m_catchUpRequestIds.isEmpty() )
      m_liveSinceCatchUp.clear();
    return;
  }
  if( request_id.isNull() || request_id != m_pendingListRequestId )
    return; // a stale reply, or an answer to some other caller's own requestFileTransfers() -- Core hands out one request_id per call, never scoped to a listener

  beginResetModel();
  m_records.clear();
  for( const FileTransferRecord& record : records )
  {
    if( isTrackedState( record.state ) )
      m_records.append( record );
  }
  endResetModel();
  emit countChanged();
}

void FileTransferListModel::catchUp()
{
  m_liveSinceCatchUp.clear();
  const auto owed = [ this ]( const QUuid& request_id ) { m_catchUpRequestIds.insert( request_id ); };
  QSet<QUuid> message_ids;
  for( const FileTransferRecord& record : std::as_const( m_records ) )
    message_ids.insert( record.messageId );
  for( const QUuid& message_id : std::as_const( message_ids ) )
    m_coreClient.requestFileTransfersOf( message_id, this, owed );
  m_coreClient.requestFileTransfers( this, owed );
}

void FileTransferListModel::noteLive( const QUuid& message_id, const QUuid& peer_uuid )
{
  if( !m_catchUpRequestIds.isEmpty() )
    m_liveSinceCatchUp.insert( { message_id, peer_uuid } );
}

void FileTransferListModel::upsertOrRemoveRecord( const FileTransferRecord& record )
{
  if( !isTrackedState( record.state ) )
  {
    removeRow( record.messageId, record.peerUuid );
    return;
  }

  const int row = rowForKey( record.messageId, record.peerUuid );
  if( row >= 0 )
  {
    m_records[ row ] = record;
    const QModelIndex model_index = index( row );
    emit dataChanged( model_index, model_index );
    return;
  }

  beginInsertRows( QModelIndex(), m_records.size(), m_records.size() );
  m_records.append( record );
  endInsertRows();
  emit countChanged();
}

void FileTransferListModel::removeRow( const QUuid& message_id, const QUuid& peer_uuid )
{
  const int row = rowForKey( message_id, peer_uuid );
  if( row < 0 )
    return;

  beginRemoveRows( QModelIndex(), row, row );
  m_records.removeAt( row );
  endRemoveRows();
  emit countChanged();
}

int FileTransferListModel::rowForKey( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  const auto it = std::find_if( m_records.cbegin(), m_records.cend(), [ &message_id, &peer_uuid ]( const FileTransferRecord& r )
  {
    return r.messageId == message_id && r.peerUuid == peer_uuid;
  } );

  return ( it == m_records.cend() ) ? -1 : static_cast<int>( std::distance( m_records.cbegin(), it ) );
}

bool FileTransferListModel::isTrackedState( FileTransferState state )
{
  switch( state )
  {
  case FileTransferState::Offered:
  case FileTransferState::Accepted:
  case FileTransferState::Requesting:
  case FileTransferState::Transferring:
  case FileTransferState::Paused:
    return true;
  default:
    return false;
  }
}
