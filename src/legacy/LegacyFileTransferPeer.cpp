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

#include "LegacyFileTransferPeer.h"
#include "FileTransferDestination.h"
#include "LegacyCodec.h"
#include "LegacyDirectory.h"
#include "Log.h"
#include "LogText.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>

namespace
{

/** Message ids on the file port only have to be non-zero; the old side never reads them. */
constexpr quint64 c_firstMessageId = 1;

} // namespace


LegacyFileTransferPeer::LegacyFileTransferPeer( const LegacyFileTransferConfig& config, QObject* parent )
 : QObject( parent ),
   m_config( config ),
   mp_socket( new LegacyConnectionSocket( config.socketConfig, this ) )
{
  setObjectName( "LegacyFileTransferPeer" );

  connect( mp_socket, &LegacyConnectionSocket::handshakeCompleted, this, &LegacyFileTransferPeer::onHandshakeCompleted );
  connect( mp_socket, &LegacyConnectionSocket::rawFrameReceived, this, &LegacyFileTransferPeer::onRawFrameReceived );
  connect( mp_socket, &LegacyConnectionSocket::abortRequest, this, &LegacyFileTransferPeer::onSocketAbortRequested );
  connect( mp_socket, &QAbstractSocket::disconnected, this, &LegacyFileTransferPeer::onSocketDisconnected );
  connect( mp_socket, &QAbstractSocket::errorOccurred, this, &LegacyFileTransferPeer::onSocketError );
}

LegacyFileTransferPeer::~LegacyFileTransferPeer()
{
  if( !m_isStopped )
  {
    m_isStopped = true;
    closeAll();
  }
}

bool LegacyFileTransferPeer::isStopped( State state ) noexcept
{
  return state == State::Completed || state == State::Failed || state == State::Canceled || state == State::Paused;
}

void LegacyFileTransferPeer::startDownload( const QUuid& message_id, const QUuid& peer_uuid, const NetworkAddress& address, const LegacyFileInfo& offer, const QString& partial_path,
                                            qint64 requested_offset )
{
  m_direction = Direction::Download;
  m_messageId = message_id;
  m_peerUuid = peer_uuid;
  m_fileInfo = offer;
  m_startedMsecs = QDateTime::currentMSecsSinceEpoch();
  m_state = State::Request;

  QDir().mkpath( QFileInfo( partial_path ).absolutePath() );
  m_file.setFileName( partial_path );
  mp_download = &m_file;

  // The old FileTransferPeer::sendDownloadRequest() with resume always on:
  // what the partial holds is the starting position -- capped at what the
  // owner has recorded, since bytes past a checkpoint are not trusted.
  qint64 starting_position = 0;
  const QFileInfo partial( m_file.fileName() );
  if( partial.exists() )
  {
    starting_position = partial.size();
    if( starting_position > requested_offset )
    {
      if( m_file.resize( requested_offset ) )
        starting_position = requested_offset;
      else
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot truncate the partial" << qPrintable( LogText::path( m_file.fileName() ) ) << "to" << requested_offset << "bytes:" << qPrintable( m_file.errorString() );
    }
  }
  if( starting_position > offer.size )
    starting_position = offer.size;
  m_bytesTransferred = starting_position;
  m_totalBytesTransferred = starting_position;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starts downloading" << qPrintable( LogText::file( QUuid(), offer.fileName, offer.size ) ) << "for message"
                       << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "from" << qPrintable( address.toString() )
                       << "at position" << starting_position << "of" << offer.size;
  mp_socket->connectToNetworkAddress( address );
}

void LegacyFileTransferPeer::startDownloadInMemory( const QUuid& message_id, const QUuid& peer_uuid, const NetworkAddress& address, const LegacyFileInfo& offer,
                                                    qint64 max_bytes )
{
  m_direction = Direction::Download;
  m_messageId = message_id;
  m_peerUuid = peer_uuid;
  m_fileInfo = offer;
  m_startedMsecs = QDateTime::currentMSecsSinceEpoch();
  m_state = State::Request;
  m_bytesTransferred = 0;
  m_totalBytesTransferred = 0;
  mp_download = &m_downloadBuffer;
  if( offer.size > max_bytes || !m_downloadBuffer.open( QIODevice::WriteOnly ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot download" << qPrintable( LogText::file( QUuid(), offer.fileName, offer.size ) ) << "into memory -- at most" << max_bytes << "bytes";
    fail( Failure::FileError );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starts downloading" << qPrintable( LogText::file( QUuid(), offer.fileName, offer.size ) ) << "into memory for message"
                       << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "from" << qPrintable( address.toString() );
  mp_socket->connectToNetworkAddress( address );
}

void LegacyFileTransferPeer::confirmReceived()
{
  if( m_isStopped || !m_lastConfirmationHeld )
    return;
  m_lastConfirmationHeld = false;
  if( !sendConfirmation() )
    return;
  complete();
}

void LegacyFileTransferPeer::refuseReceived()
{
  if( m_isStopped || !m_lastConfirmationHeld )
    return;
  m_lastConfirmationHeld = false;
  fail( Failure::FileError );
}

void LegacyFileTransferPeer::startUpload( qintptr socket_descriptor )
{
  m_direction = Direction::Upload;
  m_startedMsecs = QDateTime::currentMSecsSinceEpoch();
  m_state = State::Request;
  mp_socket->initSocket( socket_descriptor );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "waits for an upload request from" << qPrintable( mp_socket->networkAddress().toString() );
}

void LegacyFileTransferPeer::grantUpload( const QUuid& message_id, const LegacyFileInfo& file, const QString& local_path )
{
  if( m_isStopped || m_direction != Direction::Upload || m_state != State::Request )
    return;

  // The old FileTransferPeer::sendFileHeader(): the requested starting
  // position clamped, and a request for the whole file already held
  // completing at once (FileTransfer::checkUploadRequest()). **Never size
  // and date refreshed from disk**, as the old one did: a file edited
  // since the offer is not the one offered, and is not sent.
  const qint64 requested_position = m_fileInfo.startingPosition;
  m_messageId = message_id;
  m_file.setFileName( local_path );
  const QFileInfo file_now( local_path );
  if( !file_now.exists() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot upload" << qPrintable( LogText::path( local_path ) ) << "-- the file no longer exists";
    fail( Failure::FileError );
    return;
  }

  if( file_now.size() != file.size || ( file.lastModified.isValid() && file_now.lastModified().toSecsSinceEpoch() != file.lastModified.toSecsSinceEpoch() ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot upload" << qPrintable( LogText::path( local_path ) ) << "-- the file was changed after it was offered";
    fail( Failure::FileError );
    return;
  }

  mp_upload = &m_file;
  beginUpload( message_id, file, requested_position, LogText::path( local_path ) );
}

void LegacyFileTransferPeer::grantUploadBytes( const QUuid& message_id, const LegacyFileInfo& file, const QByteArray& bytes )
{
  if( m_isStopped || m_direction != Direction::Upload || m_state != State::Request )
    return;

  const qint64 requested_position = m_fileInfo.startingPosition;
  m_messageId = message_id;
  if( bytes.size() != file.size )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot upload" << qPrintable( LogText::file( QUuid(), file.fileName, file.size ) ) << "--" << bytes.size() << "bytes found for it";
    fail( Failure::FileError );
    return;
  }
  m_uploadBuffer.setData( bytes );
  m_uploadBuffer.open( QIODevice::ReadOnly );
  mp_upload = &m_uploadBuffer;
  beginUpload( message_id, file, requested_position, LogText::file( QUuid(), file.fileName, file.size ) );
}

void LegacyFileTransferPeer::beginUpload( const QUuid& message_id, const LegacyFileInfo& file, qint64 requested_position, const QString& what )
{
  LegacyFileInfo header = file;
  header.startingPosition = qBound( qint64( 0 ), requested_position, header.size );
  m_fileInfo = header;
  m_bytesTransferred = header.startingPosition;
  m_totalBytesTransferred = 0;

  if( header.startingPosition == header.size )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "skips uploading" << qPrintable( LogText::file( QUuid(), header.fileName ) ) << "-- the peer already holds all" << header.size << "bytes";
    m_totalBytesTransferred = header.size;
    complete();
    return;
  }

  if( !sendMessage( LegacyCodec::fileMessage( header, c_firstMessageId ) ) )
  {
    fail( Failure::ConnectionFailed );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starts uploading" << qPrintable( what ) << "for message"
                       << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "from position" << header.startingPosition << "of" << header.size;
  setState( State::Transferring );
}

void LegacyFileTransferPeer::refuseUpload()
{
  if( m_isStopped )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refuses the upload request from" << qPrintable( mp_socket->networkAddress().toString() );
  fail( Failure::Refused );
}

void LegacyFileTransferPeer::pause()
{
  if( m_state != State::Transferring || m_lastConfirmationHeld )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "is pausing the transfer of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) );
  setState( State::Pausing );
}

void LegacyFileTransferPeer::cancel()
{
  if( m_isStopped )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "cancels the transfer of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) );
  m_isStopped = true;
  m_lastConfirmationHeld = false;
  releaseDownloadBuffer();
  mp_socket->abortConnection();
  if( m_file.isOpen() )
    m_file.close();
  if( m_direction == Direction::Download && FileTransferDestination::isPartialPath( m_file.fileName() ) && m_file.exists() && !m_file.remove() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot remove the partial" << qPrintable( LogText::path( m_file.fileName() ) );
  setState( State::Canceled );
  emit finished();
}

void LegacyFileTransferPeer::onTickEvent()
{
  // Not started yet (m_startedMsecs is set only by startDownload()/
  // startUpload()): a tick in between must not read an epoch-old start as a
  // request timeout and stop the peer for good.
  if( m_isStopped || m_startedMsecs == 0 )
    return;

  mp_socket->onTickEvent(); // its handshake timeout; nothing else once in raw-frame mode
  if( m_isStopped )
    return;

  if( m_state == State::Request || m_state == State::FileHeader )
  {
    if( QDateTime::currentMSecsSinceEpoch() - m_startedMsecs > m_config.requestTimeoutMsecs )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "timed out before any byte of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "with" << qPrintable( mp_socket->networkAddress().toString() );
      fail( Failure::Timeout );
    }
    return;
  }

  // The old FileTransferPeer::onTickEvent() with resume always on: silence
  // pauses -- never while this side holds the last confirmation: the
  // silence is its own.
  if( m_lastConfirmationHeld )
    return;
  if( ( m_state == State::Transferring || m_state == State::Pausing ) && mp_socket->activityIdleMsecs() > m_config.socketConfig.pongTimeoutMsecs )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "pauses the transfer of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "after" << mp_socket->activityIdleMsecs() << "ms of silence";
    if( m_direction == Direction::Download )
    {
      m_state = State::Pausing;
      m_bytesTransferred = 0;
      (void)sendConfirmation();
    }
    setPaused();
  }
}

void LegacyFileTransferPeer::onHandshakeCompleted( const LegacyHello& peer_hello )
{
  const QUuid hello_uuid = m_config.peerUuidOf ? m_config.peerUuidOf( peer_hello ) : LegacyDirectory().userUuid( LegacyDirectory::recordOf( peer_hello ) );
  if( m_direction == Direction::Download )
  {
    if( hello_uuid != m_peerUuid )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "reached" << qPrintable( hello_uuid.toString( QUuid::WithoutBraces ) )
                             << "on the file port instead of" << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) );
      fail( Failure::PeerMismatch );
      return;
    }
  }
  else
    m_peerUuid = hello_uuid;

  if( !mp_socket->enterRawFrameMode() )
  {
    fail( Failure::ConnectionFailed );
    return;
  }

  if( m_direction == Direction::Download )
    sendDownloadRequest();
}

void LegacyFileTransferPeer::onRawFrameReceived( const QByteArray& payload )
{
  if( m_isStopped )
    return;

  if( m_direction == Direction::Download )
  {
    if( m_state == State::FileHeader )
      onFileHeaderReceived( payload );
    else if( m_state == State::Transferring || m_state == State::Pausing )
      onChunkReceived( payload );
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discards" << payload.size() << "bytes received while downloading in state" << static_cast<int>( m_state );
    return;
  }

  if( m_state == State::Request )
    onUploadRequestReceived( payload );
  else if( m_state == State::Transferring || m_state == State::Pausing )
    onConfirmationReceived( payload );
  else
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discards" << payload.size() << "bytes received while uploading in state" << static_cast<int>( m_state );
}

void LegacyFileTransferPeer::onSocketAbortRequested()
{
  if( m_isStopped )
    return;
  if( m_state == State::Transferring || m_state == State::Pausing )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "lost the connection while transferring" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "-- paused";
    setPaused();
  }
  else
    fail( Failure::ConnectionFailed );
}

void LegacyFileTransferPeer::onSocketDisconnected()
{
  onSocketAbortRequested();
}

void LegacyFileTransferPeer::onSocketError( QAbstractSocket::SocketError error )
{
  if( m_isStopped )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "socket error" << error << "with" << qPrintable( mp_socket->networkAddress().toString() ) << ":" << qPrintable( mp_socket->errorString() );
  onSocketAbortRequested();
}

void LegacyFileTransferPeer::setState( State state )
{
  if( m_state == state )
    return;
  m_state = state;
  emit stateChanged( m_state );
}

void LegacyFileTransferPeer::complete()
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "completed the transfer of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName ) ) << "(" << m_fileInfo.size << "bytes ) with" << qPrintable( mp_socket->networkAddress().toString() )
                       << "for message" << qPrintable( m_messageId.isNull() ? QStringLiteral( "-" ) : m_messageId.toString( QUuid::WithoutBraces ) ); // the file is never named: the message tells which
  m_isStopped = true;
  closeAll();
  setState( State::Completed );
  emit completed();
  emit finished();
}

void LegacyFileTransferPeer::fail( Failure failure )
{
  if( m_isStopped )
    return;
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "failed transferring" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "with" << qPrintable( mp_socket->networkAddress().toString() ) << "-- failure" << static_cast<int>( failure );
  m_isStopped = true;
  m_lastConfirmationHeld = false;
  releaseDownloadBuffer();
  mp_socket->abortConnection();
  if( m_file.isOpen() )
    m_file.close();
  setState( State::Failed );
  emit failed( failure );
  emit finished();
}

void LegacyFileTransferPeer::setPaused()
{
  if( m_isStopped )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "paused the transfer of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "at" << m_totalBytesTransferred << "bytes";
  m_isStopped = true;
  closeAll();
  setState( State::Paused );
  emit finished();
}

void LegacyFileTransferPeer::closeAll()
{
  releaseDownloadBuffer();
  if( mp_socket->isOpen() )
    mp_socket->closeConnection();
  if( m_file.isOpen() )
  {
    m_file.flush();
    m_file.close();
  }
}

void LegacyFileTransferPeer::releaseDownloadBuffer()
{
  if( !m_downloadBuffer.isOpen() )
    return;
  m_downloadBuffer.close();
  m_downloadBuffer.setData( QByteArray() ); // an in-memory note is never kept here past its end
}

bool LegacyFileTransferPeer::sendMessage( const LegacyMessage& message )
{
  return mp_socket->sendRawFrame( LegacyCodec::encode( message ) );
}

// Download

void LegacyFileTransferPeer::sendDownloadRequest()
{
  LegacyFileInfo request = m_fileInfo;
  request.hostPort = 0;
  request.startingPosition = m_totalBytesTransferred;
  if( !sendMessage( LegacyCodec::fileMessage( request, c_firstMessageId ) ) )
  {
    fail( Failure::ConnectionFailed );
    return;
  }

  if( m_totalBytesTransferred == m_fileInfo.size )
  {
    // The old sendDownloadRequest(): a request for the whole file completes
    // by itself, and the old uploader completes too without a header.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "skips downloading" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName ) ) << "-- the partial already holds all" << m_fileInfo.size << "bytes";
    complete();
    return;
  }

  setState( State::FileHeader );
}

void LegacyFileTransferPeer::onFileHeaderReceived( const QByteArray& payload )
{
  bool ok = false;
  const LegacyMessage message = LegacyCodec::decode( payload, &ok );
  const LegacyFileInfo header = ok ? LegacyCodec::fileInfoFromMessage( message, &ok ) : LegacyFileInfo();
  if( !ok )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received an invalid file header from" << qPrintable( mp_socket->networkAddress().toString() );
    fail( Failure::InvalidData );
    return;
  }

  // The old checkDownloadData(): a header that does not grant the requested
  // position restarts -- from the position it grants, which an old uploader
  // with resume off makes 0.
  if( header.startingPosition != m_totalBytesTransferred )
  {
    const qint64 granted_position = qBound( qint64( 0 ), header.startingPosition, m_totalBytesTransferred );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked for position" << m_totalBytesTransferred << "but the sender restarts" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) ) << "from" << granted_position;
    const bool resized = mp_download == &m_downloadBuffer ? ( m_downloadBuffer.buffer().resize( granted_position ), m_downloadBuffer.seek( granted_position ) )
                                                          : ( !m_file.exists() || m_file.resize( granted_position ) );
    if( !resized )
    {
      fail( Failure::FileError );
      return;
    }
    m_bytesTransferred = granted_position;
    m_totalBytesTransferred = granted_position;
  }

  // **Never above the accepted offer**: the size limit and the disk-space
  // check were made on the offer's; a header that grows it would stream
  // past both (a 1 KB offer, 100 GB of data).
  if( header.size > m_fileInfo.size )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the file header from" << qPrintable( mp_socket->networkAddress().toString() ) << "says"
                            << header.size << "bytes for" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName ) ) << "-- the accepted offer said" << m_fileInfo.size;
    fail( Failure::InvalidData );
    return;
  }
  m_fileInfo.size = header.size;
  if( header.lastModified.isValid() )
    m_fileInfo.lastModified = header.lastModified;
  setState( State::Transferring );

  // The first confirmation acknowledges the starting position, exactly as the old side does.
  if( !sendConfirmation() )
    return;
  if( m_totalBytesTransferred == m_fileInfo.size )
  {
    complete();
  }
}

void LegacyFileTransferPeer::onChunkReceived( const QByteArray& chunk )
{
  if( mp_download == &m_file && !m_file.isOpen() && !m_file.open( QIODevice::WriteOnly | QIODevice::Append ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot open the partial" << qPrintable( LogText::path( m_file.fileName() ) ) << ":" << qPrintable( m_file.errorString() );
    fail( Failure::FileError );
    return;
  }

  if( m_totalBytesTransferred + chunk.size() > m_fileInfo.size )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received" << m_totalBytesTransferred + chunk.size() << "bytes of" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName ) ) << "whose size is" << m_fileInfo.size;
    fail( Failure::InvalidData );
    return;
  }

  if( !mp_download || mp_download->write( chunk ) != chunk.size() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot write the partial" << qPrintable( LogText::path( m_file.fileName() ) ) << ":" << qPrintable( mp_download ? mp_download->errorString() : QString() );
    fail( Failure::FileError );
    return;
  }

  m_bytesTransferred = chunk.size();
  m_totalBytesTransferred += chunk.size();
  if( mp_download == &m_downloadBuffer && m_totalBytesTransferred == m_fileInfo.size && m_state == State::Transferring )
  {
    // Whole, in memory: handed over, its last chunk confirmed only once the owner keeps it.
    m_lastConfirmationHeld = true;
    emit progress( m_totalBytesTransferred );
    emit receivedInMemory( m_downloadBuffer.data() );
    return;
  }
  // Decided before the confirmation goes out, so a pause() called from a
  // progress() slot applies to the next chunk's confirmation, never to one
  // already sent without the pause command.
  const bool announced_pause = m_state == State::Pausing;
  if( !sendConfirmation() )
    return;
  emit progress( m_totalBytesTransferred );

  if( announced_pause )
  {
    setPaused();
    return;
  }

  if( m_totalBytesTransferred == m_fileInfo.size )
  {
    complete();
  }
}

bool LegacyFileTransferPeer::sendConfirmation()
{
  const bool pausing = m_state == State::Pausing;
  if( mp_socket->sendRawFrame( LegacyCodec::bytesArrivedConfirmation( m_bytesTransferred, m_totalBytesTransferred, pausing ) ) )
    return true;
  fail( Failure::ConnectionFailed );
  return false;
}

// Upload

void LegacyFileTransferPeer::onUploadRequestReceived( const QByteArray& payload )
{
  bool ok = false;
  const LegacyMessage message = LegacyCodec::decode( payload, &ok );
  const LegacyFileInfo request = ok ? LegacyCodec::fileInfoFromMessage( message, &ok ) : LegacyFileInfo();
  if( !ok )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received an invalid upload request from" << qPrintable( mp_socket->networkAddress().toString() );
    fail( Failure::InvalidData );
    return;
  }

  m_fileInfo = request;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received a request for file id" << request.id << "(" << qPrintable( LogText::file( QUuid(), request.fileName ) ) << ") from position" << request.startingPosition;
  emit uploadRequested( m_peerUuid, request );
}

void LegacyFileTransferPeer::onConfirmationReceived( const QByteArray& payload )
{
  // The old checkUploading().
  qint64 bytes_arrived = 0;
  qint64 total_bytes_arrived = 0;
  bool peer_pausing = false;
  if( !LegacyCodec::parseBytesArrivedConfirmation( payload, &bytes_arrived, &total_bytes_arrived, &peer_pausing ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received an invalid confirmation from" << qPrintable( mp_socket->networkAddress().toString() );
    fail( Failure::InvalidData );
    return;
  }

  if( bytes_arrived <= 0 && peer_pausing )
  {
    setPaused();
    return;
  }

  if( bytes_arrived != m_bytesTransferred )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "sent" << m_bytesTransferred << "bytes but the peer confirmed" << bytes_arrived;
    fail( Failure::InvalidData );
    return;
  }

  m_totalBytesTransferred += m_bytesTransferred;
  emit progress( m_totalBytesTransferred );

  if( ( total_bytes_arrived > 0 && m_totalBytesTransferred != total_bytes_arrived ) || m_totalBytesTransferred > m_fileInfo.size )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "uploaded" << m_totalBytesTransferred << "bytes but the peer holds" << total_bytes_arrived << "of a file of" << m_fileInfo.size;
    fail( Failure::InvalidData );
    return;
  }

  if( m_totalBytesTransferred == m_fileInfo.size )
  {
    complete();
    return;
  }

  if( peer_pausing )
  {
    setPaused();
    return;
  }

  sendChunk();
}

void LegacyFileTransferPeer::sendChunk()
{
  if( m_state != State::Transferring )
    return; // Pausing: nothing more goes out, the peer's idle check does the rest

  if( mp_upload == nullptr )
  {
    fail( Failure::FileError );
    return;
  }
  if( !mp_upload->isOpen() )
  {
    if( !mp_upload->open( QIODevice::ReadOnly ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot open" << qPrintable( LogText::path( m_file.fileName() ) ) << ":" << qPrintable( mp_upload->errorString() );
      fail( Failure::FileError );
      return;
    }
  }

  if( m_totalBytesTransferred >= mp_upload->size() || !mp_upload->seek( m_totalBytesTransferred ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot seek to" << m_totalBytesTransferred << "in" << qPrintable( LogText::file( QUuid(), m_fileInfo.fileName, m_fileInfo.size ) );
    fail( Failure::FileError );
    return;
  }

  const QByteArray chunk = mp_upload->read( LegacyCodec::c_fileTransferChunkSize );
  if( chunk.isEmpty() )
  {
    fail( Failure::FileError );
    return;
  }

  if( !mp_socket->sendRawFrame( chunk ) )
  {
    fail( Failure::ConnectionFailed );
    return;
  }
  m_bytesTransferred = chunk.size();
}
