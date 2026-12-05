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

#include "LegacyFileTransferServer.h"
#include "ExclusivePortListener.h"
#include "FileTransferDestination.h"
#include "LegacyCodec.h"
#include "LegacyDatabase.h"
#include "LegacyInboundSniffer.h"
#include "Log.h"
#include "LogText.h"
#include "NetworkAddress.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <algorithm>
#include <utility>

namespace
{

/** The old ids start at 1000 per process; ours start somewhere random above it, so a restart never reuses one an old peer may still hold. */
constexpr quint64 c_firstFileId = 1000;
constexpr quint32 c_fileIdRandomSpan = 1u << 30;

} // namespace


LegacyFileTransferServer::LegacyFileTransferServer( const LegacyFileTransferConfig& config, QObject* parent )
 : QTcpServer( parent ),
   m_config( config ),
   m_nextFileId( c_firstFileId + QRandomGenerator::global()->bounded( c_fileIdRandomSpan ) )
{
  setObjectName( "LegacyFileTransferServer" );
}

LegacyFileTransferServer::~LegacyFileTransferServer()
{
  stop();
}

void LegacyFileTransferServer::setDatabase( LegacyDatabase* database ) noexcept
{
  mp_database = database;
}

void LegacyFileTransferServer::setLocalCircles( const CircleList& circles )
{
  m_config.socketConfig.localCircles = circles;
  m_config.socketConfig.localHello.workgroups = LegacyCodec::workgroupsFromCircles( circles );
}

void LegacyFileTransferServer::loadPersisted()
{
  if( !mp_database )
    return;

  const QList<LegacyFileTransferRecord> records = mp_database->loadFileTransfers();
  for( const LegacyFileTransferRecord& record : records )
    m_records.insert( keyFor( record.messageId, record.peerUuid, record.direction ), record );
  if( !records.isEmpty() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "loaded" << records.size() << "persisted legacy file transfers";
}

bool LegacyFileTransferServer::start()
{
  if( isListening() )
    return true;

  QString error_string;
  if( !ExclusivePortListener::listen( *this, m_config.listenAddress, m_config.listenPort, &error_string ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot bind the legacy file transfer port" << m_config.listenPort << "--" << qPrintable( error_string );
    bool bound = false;
    for( const quint16 offered_port : offeredPorts() )
    {
      if( ExclusivePortListener::listen( *this, m_config.listenAddress, offered_port ) )
      {
        bound = true;
        break;
      }
    }
    if( !bound && !ExclusivePortListener::listen( *this, m_config.listenAddress, 0, &error_string ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot bind any legacy file transfer port:" << qPrintable( error_string );
      return false;
    }
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "listens on" << qPrintable( serverAddress().toString() ) << "port" << serverPort();
  return true;
}

void LegacyFileTransferServer::stop()
{
  if( isListening() )
    close();

  const QList<LegacyFileTransferPeer*> peers = m_peers;
  m_peers.clear();
  m_inboundHosts.clear();
  for( LegacyFileTransferPeer* peer : peers )
  {
    disconnect( peer, nullptr, this, nullptr );
    delete peer;
  }
}

quint16 LegacyFileTransferServer::listenPort() const
{
  return isListening() ? serverPort() : 0;
}

void LegacyFileTransferServer::setDownloadFolderPath( const QString& folder_path )
{
  m_config.downloadFolderPath = folder_path;
}

LegacyFileInfo LegacyFileTransferServer::registerOutgoingOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const QString& file_name, qint64 size,
                                                                const QString& mime_type, const QDateTime& last_modified, const QString& chat_private_id, const QByteArray& content_sha256,
                                                                bool is_voice_message, qint64 duration_ms )
{
  // A file BeeBEEP made has no path: its content hash names it in the vault.
  const bool from_vault = local_path.isEmpty() && !content_sha256.isEmpty();
  if( message_id.isNull() || peer_uuid.isNull() || ( !from_vault && !QFileInfo::exists( local_path ) ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot offer" << qPrintable( LogText::path( local_path ) ) << "-- null ids or missing file";
    return LegacyFileInfo();
  }

  // The old Protocol::fileInfo() for a chat attachment.
  LegacyFileInfo offer;
  offer.fileName = file_name;
  offer.hostPort = listenPort();
  offer.size = size;
  offer.id = mintFileId();
  offer.password = LegacyCodec::newFilePassword();
  offer.fileHash = LegacyCodec::legacyFileHash( file_name, size, last_modified.toLocalTime() );
  offer.chatPrivateId = chat_private_id;
  offer.lastModified = last_modified.toUTC();
  offer.mimeType = mime_type;
  offer.contentType = is_voice_message ? LegacyFileInfo::ContentType::VoiceMessage : LegacyFileInfo::ContentType::File;
  offer.durationMs = is_voice_message && duration_ms > 0 ? duration_ms : -1;
  offer.contentSha256 = content_sha256;

  LegacyFileTransferRecord record;
  record.messageId = message_id;
  record.peerUuid = peer_uuid;
  record.direction = FileTransferRecord::Direction::Send;
  record.info = offer;
  record.localPath = local_path;
  record.updatedAt = QDateTime::currentDateTimeUtc();
  store( record );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "offers" << qPrintable( LogText::file( QUuid(), file_name, size ) ) << "as legacy file id" << offer.id << "for message"
                       << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "to" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) ) << "on port" << offer.hostPort;
  return offer;
}

void LegacyFileTransferServer::registerOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const ChatMessageAttachment& attachment )
{
  const QDateTime last_modified = local_path.isEmpty() ? QDateTime::currentDateTimeUtc() : QFileInfo( local_path ).lastModified();
  (void)registerOutgoingOffer( message_id, peer_uuid, local_path, attachment.fileName, attachment.fileSize, attachment.mimeType, last_modified,
                               QString(), attachment.contentHash, attachment.isVoiceMessage, attachment.durationMs );
}

void LegacyFileTransferServer::registerVoiceOffer( const QUuid& message_id, const QUuid& peer_uuid, const ChatMessageAttachment& attachment, qint64 wav_size,
                                                   const QByteArray& wav_sha256 )
{
  if( const std::optional<LegacyFileTransferRecord> existing = record( message_id, peer_uuid, FileTransferRecord::Direction::Send ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "keeps its offer of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "to"
                         << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) ) << "as legacy file id" << existing->info.id;
    return;
  }
  if( wav_sha256.isEmpty() )
  {
    registerOffer( message_id, peer_uuid, QString(), attachment );
    return;
  }

  const qsizetype dot = attachment.fileName.lastIndexOf( QLatin1Char( '.' ) );
  const QString wav_name = ( dot > 0 ? attachment.fileName.left( dot ) : attachment.fileName ) + QLatin1String( ".wav" );
  const LegacyFileInfo offer = registerOutgoingOffer( message_id, peer_uuid, QString(), wav_name, wav_size, QStringLiteral( "audio/wav" ), QDateTime::currentDateTimeUtc(),
                                                      QString(), wav_sha256, true, attachment.durationMs );
  std::optional<LegacyFileTransferRecord> stored = offer.isValid() ? record( message_id, peer_uuid, FileTransferRecord::Direction::Send ) : std::nullopt;
  if( !stored )
    return;
  stored->vaultContentHash = attachment.contentHash;
  stored->vaultSize = attachment.fileSize;
  store( *stored );
}

bool LegacyFileTransferServer::registerIncomingOffer( const QUuid& message_id, const QUuid& peer_uuid, const QHostAddress& peer_host, const LegacyFileInfo& offer )
{
  if( message_id.isNull() || peer_uuid.isNull() || peer_host.isNull() || !offer.isValid() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot register an incoming offer -- null ids, null host or invalid offer";
    return false;
  }

  LegacyFileTransferRecord record;
  record.messageId = message_id;
  record.peerUuid = peer_uuid;
  record.direction = FileTransferRecord::Direction::Receive;
  record.info = offer;
  record.peerHost = peer_host;
  // The same offer sent again (the old client after a restart): a download already named keeps its partial, to resume it.
  if( const std::optional<LegacyFileTransferRecord> known = this->record( message_id, peer_uuid, FileTransferRecord::Direction::Receive ) )
    record.localPath = known->localPath;
  record.updatedAt = QDateTime::currentDateTimeUtc();
  store( record );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "registered the offer of" << qPrintable( LogText::file( QUuid(), offer.fileName, offer.size ) ) << "(legacy file id" << offer.id << ") for message"
                       << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "from" << qPrintable( peer_host.toString() ) << "port" << offer.hostPort;
  return true;
}

std::optional<LegacyFileTransferRecord> LegacyFileTransferServer::record( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction ) const
{
  const auto it = m_records.constFind( keyFor( message_id, peer_uuid, direction ) );
  if( it == m_records.constEnd() )
    return std::nullopt;
  return it.value();
}

std::optional<LegacyFileInfo> LegacyFileTransferServer::outgoingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  const std::optional<LegacyFileTransferRecord> send_record = record( message_id, peer_uuid, FileTransferRecord::Direction::Send );
  if( !send_record )
    return std::nullopt;
  if( !isListening() )
    return std::nullopt;
  LegacyFileInfo offer = send_record->info;
  offer.hostPort = listenPort();
  return offer;
}

std::optional<QUuid> LegacyFileTransferServer::outgoingMessageId( quint64 file_id, const QUuid& peer_uuid ) const
{
  for( const LegacyFileTransferRecord& record : m_records )
  {
    if( record.isSend() && record.info.id == file_id && record.peerUuid == peer_uuid )
      return record.messageId;
  }
  return std::nullopt;
}

std::optional<LegacyFileInfo> LegacyFileTransferServer::incomingOffer( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  const std::optional<LegacyFileTransferRecord> receive_record = record( message_id, peer_uuid, FileTransferRecord::Direction::Receive );
  if( !receive_record )
    return std::nullopt;
  return receive_record->info;
}

bool LegacyFileTransferServer::startDownload( const QUuid& message_id, const QUuid& peer_uuid, qint64 requested_offset )
{
  const std::optional<LegacyFileTransferRecord> receive_record = record( message_id, peer_uuid, FileTransferRecord::Direction::Receive );
  if( !receive_record )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot download message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- no offer registered from" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) );
    return false;
  }

  if( runningPeer( message_id, peer_uuid ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "already transferring message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) );
    return false;
  }

  LegacyFileTransferRecord started = *receive_record;
  if( started.info.isVoiceMessage() )
  {
    LegacyFileTransferPeer* peer = createPeer();
    if( m_preNativePeers.contains( peer_uuid ) )
      peer->setPeerKnownPreNative();
    peer->startDownloadInMemory( message_id, peer_uuid, NetworkAddress( started.peerHost, started.info.hostPort ), started.info,
                                 ChatMessageAttachment::c_maxLegacyVoiceMessageBytes );
    emit transferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Requesting );
    return true;
  }
  if( started.localPath.isEmpty() )
  {
    started.localPath = makePartial( started );
    if( started.localPath.isEmpty() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot download message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- no partial can be made for it";
      return false;
    }
    started.updatedAt = QDateTime::currentDateTimeUtc();
    store( started );
  }

  LegacyFileTransferPeer* peer = createPeer();
  if( m_preNativePeers.contains( peer_uuid ) )
    peer->setPeerKnownPreNative();
  peer->startDownload( message_id, peer_uuid, NetworkAddress( started.peerHost, started.info.hostPort ), started.info, started.localPath,
                       qMax( qint64( 0 ), requested_offset ) );
  emit transferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Requesting );
  return true;
}

void LegacyFileTransferServer::setPeerPreNative( const QUuid& peer_uuid, bool pre_native )
{
  if( pre_native )
    m_preNativePeers.insert( peer_uuid );
  else
    m_preNativePeers.remove( peer_uuid );
}

void LegacyFileTransferServer::settleReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, bool kept )
{
  LegacyFileTransferPeer* peer = runningPeer( message_id, peer_uuid );
  if( !peer || peer->direction() != LegacyFileTransferPeer::Direction::Download )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no download of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "left to settle";
    return;
  }
  if( kept )
    peer->confirmReceived();
  else
    peer->refuseReceived();
}

void LegacyFileTransferServer::pause( const QUuid& message_id, const QUuid& peer_uuid )
{
  if( LegacyFileTransferPeer* peer = runningPeer( message_id, peer_uuid ) )
    peer->pause();
}

void LegacyFileTransferServer::cancel( const QUuid& message_id, const QUuid& peer_uuid )
{
  if( LegacyFileTransferPeer* peer = runningPeer( message_id, peer_uuid ) )
    peer->cancel(); // reports Canceled and, for a download, deletes the partial

  const std::optional<LegacyFileTransferRecord> receive_record = record( message_id, peer_uuid, FileTransferRecord::Direction::Receive );
  // Only a partial this side made, never a file the person keeps.
  if( receive_record && FileTransferDestination::isPartialPath( receive_record->localPath ) && QFile::exists( receive_record->localPath )
      && !QFile::remove( receive_record->localPath ) )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot remove the partial" << qPrintable( LogText::path( receive_record->localPath ) );

  remove( message_id, peer_uuid, FileTransferRecord::Direction::Receive );
  remove( message_id, peer_uuid, FileTransferRecord::Direction::Send );
}

void LegacyFileTransferServer::cancelEverythingWith( const QUuid& peer_uuid )
{
  QList<QUuid> message_ids;
  for( const LegacyFileTransferRecord& record : std::as_const( m_records ) )
  {
    if( record.peerUuid == peer_uuid && !message_ids.contains( record.messageId ) )
      message_ids.append( record.messageId );
  }
  for( const QUuid& message_id : std::as_const( message_ids ) )
    cancel( message_id, peer_uuid );
  if( !message_ids.isEmpty() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "dropped" << message_ids.size() << "legacy transfer(s) and offer(s) with"
                           << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) );
}

void LegacyFileTransferServer::forget( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  if( LegacyFileTransferPeer* peer = runningPeer( message_id, peer_uuid ) )
  {
    if( peer->direction() == ( direction == FileTransferRecord::Direction::Send ? LegacyFileTransferPeer::Direction::Upload : LegacyFileTransferPeer::Direction::Download ) )
    {
      disconnect( peer, nullptr, this, nullptr );
      peer->cancel();
      dropPeer( peer );
    }
  }
  remove( message_id, peer_uuid, direction );
}

void LegacyFileTransferServer::onTickEvent()
{
  // Snapshot: a tick can end a transfer, which drops the peer.
  const QList<LegacyFileTransferPeer*> peers = m_peers;
  for( LegacyFileTransferPeer* peer : peers )
  {
    if( m_peers.contains( peer ) )
      peer->onTickEvent();
  }
}

void LegacyFileTransferServer::incomingConnection( qintptr socket_descriptor )
{
  // **Through the main port's door**: nobody blocked or unlisted is served, and a host's waiting requests count in the
  // same handshake caps as its other connections. Refused before a peer, a timer or a key exchange is made.
  const QPair<QHostAddress, quint16> from = LegacyInboundSniffer::peerAddressOf( socket_descriptor );
  const QHostAddress host = NetworkAddress::normalizedHostAddress( from.first );
  if( m_admission )
  {
    const QString refusal = from.first.isNull() ? QStringLiteral( "its address could not be read" ) : m_admission( host, from.second );
    if( !refusal.isEmpty() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing a connection to the file port from" << qPrintable( from.first.toString() ) << "--" << qPrintable( refusal );
      LegacyInboundSniffer::closeDescriptor( socket_descriptor );
      return;
    }
  }
  LegacyFileTransferPeer* peer = createPeer();
  m_inboundHosts.insert( peer, host );
  peer->startUpload( socket_descriptor );
}

qsizetype LegacyFileTransferServer::pendingFrom( const QHostAddress& host ) const
{
  qsizetype pending = 0;
  for( auto it = m_inboundHosts.cbegin(); it != m_inboundHosts.cend(); ++it )
  {
    if( it.key()->state() == LegacyFileTransferPeer::State::Request && it.value() == host )
      ++pending;
  }
  return pending;
}

qsizetype LegacyFileTransferServer::pendingCount() const
{
  return std::ranges::count_if( m_inboundHosts.keys(), []( const LegacyFileTransferPeer* peer ) { return peer->state() == LegacyFileTransferPeer::State::Request; } );
}

QString LegacyFileTransferServer::keyFor( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  return message_id.toString( QUuid::WithoutBraces ) + QLatin1Char( '/' ) + peer_uuid.toString( QUuid::WithoutBraces ) + QLatin1Char( '/' ) + QString::number( static_cast<int>( direction ) );
}

LegacyFileTransferPeer* LegacyFileTransferServer::runningPeer( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  for( LegacyFileTransferPeer* peer : m_peers )
  {
    if( peer->messageId() == message_id && peer->peerUuid() == peer_uuid && !LegacyFileTransferPeer::isStopped( peer->state() ) )
      return peer;
  }
  return nullptr;
}

quint64 LegacyFileTransferServer::mintFileId()
{
  for( ;; )
  {
    const quint64 id = m_nextFileId++;
    bool taken = false;
    for( const LegacyFileTransferRecord& record : std::as_const( m_records ) )
    {
      if( record.isSend() && record.info.id == id )
      {
        taken = true;
        break;
      }
    }
    if( !taken )
      return id;
  }
}

QList<quint16> LegacyFileTransferServer::offeredPorts() const
{
  QList<LegacyFileTransferRecord> sends;
  for( const LegacyFileTransferRecord& record : m_records )
  {
    if( record.isSend() && record.info.hostPort != 0 && record.info.hostPort != m_config.listenPort )
      sends.append( record );
  }
  std::sort( sends.begin(), sends.end(), []( const LegacyFileTransferRecord& a, const LegacyFileTransferRecord& b ) { return a.updatedAt > b.updatedAt; } );

  QList<quint16> ports;
  for( const LegacyFileTransferRecord& record : std::as_const( sends ) )
  {
    if( !ports.contains( record.info.hostPort ) )
      ports.append( record.info.hostPort );
  }
  return ports;
}

void LegacyFileTransferServer::store( const LegacyFileTransferRecord& record )
{
  m_records.insert( keyFor( record.messageId, record.peerUuid, record.direction ), record );
  if( mp_database && !mp_database->saveFileTransfer( record ) )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not persist the legacy file transfer of message" << qPrintable( record.messageId.toString( QUuid::WithoutBraces ) );
}

QString LegacyFileTransferServer::makePartial( const LegacyFileTransferRecord& record ) const
{
  const QString folder_path = m_config.downloadFolderPath;
  if( folder_path.isEmpty() || !QDir().mkpath( folder_path ) )
    return QString();
  const QString final_path = FileTransferDestination::uniquePath( folder_path, record.info.fileName );
  if( final_path.isEmpty() )
    return QString();
  const QString partial_path = FileTransferDestination::partialPathFor( final_path );
  QFile partial( partial_path );
  if( !partial.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
    return QString();
  return partial_path;
}

void LegacyFileTransferServer::remove( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
{
  if( m_records.remove( keyFor( message_id, peer_uuid, direction ) ) == 0 )
    return;
  if( mp_database )
    (void)mp_database->removeFileTransfer( message_id, peer_uuid, direction );
}

LegacyFileTransferPeer* LegacyFileTransferServer::createPeer()
{
  auto* peer = new LegacyFileTransferPeer( m_config, this );
  m_peers.append( peer );
  connect( peer, &LegacyFileTransferPeer::uploadRequested, this, [ this, peer ]( const QUuid& peer_uuid, const LegacyFileInfo& request ) { onUploadRequested( peer, peer_uuid, request ); } );
  connect( peer, &LegacyFileTransferPeer::stateChanged, this, [ this, peer ]( LegacyFileTransferPeer::State state ) { onPeerStateChanged( peer, state ); } );
  connect( peer, &LegacyFileTransferPeer::progress, this, [ this, peer ]( qint64 bytes_transferred )
  {
    if( peer->messageId().isNull() )
      return;
    const bool upload = peer->direction() == LegacyFileTransferPeer::Direction::Upload;
    // A converted note's progress in the note's own bytes: the chat knows its size, never the WAV's.
    qint64 reported = bytes_transferred;
    if( upload )
    {
      const auto found = m_records.constFind( keyFor( peer->messageId(), peer->peerUuid(), FileTransferRecord::Direction::Send ) );
      if( found != m_records.constEnd() && found->isConvertedVoice() && found->info.size > 0 )
        reported = static_cast<qint64>( static_cast<double>( bytes_transferred ) * static_cast<double>( found->vaultSize ) / static_cast<double>( found->info.size ) );
    }
    emit transferProgress( peer->messageId(), peer->peerUuid(), upload ? FileTransferRecord::Direction::Send : FileTransferRecord::Direction::Receive, reported );
  } );
  connect( peer, &LegacyFileTransferPeer::receivedInMemory, this, [ this, peer ]( const QByteArray& bytes )
  {
    emit transferReceivedInMemory( peer->messageId(), peer->peerUuid(), bytes );
  } );
  connect( peer, &LegacyFileTransferPeer::completed, this, [ this, peer ]() { onPeerCompleted( peer ); } );
  connect( peer, &LegacyFileTransferPeer::finished, this, [ this, peer ]() { onPeerFinished( peer ); } );
  return peer;
}

void LegacyFileTransferServer::dropPeer( LegacyFileTransferPeer* peer )
{
  m_peers.removeAll( peer );
  m_inboundHosts.remove( peer );
  peer->deleteLater();
}

void LegacyFileTransferServer::onUploadRequested( LegacyFileTransferPeer* peer, const QUuid& peer_uuid, const LegacyFileInfo& request )
{
  // The old FileTransfer::checkUploadRequest(): the file must be one we
  // offered, with its password -- and, stricter than the old code, offered
  // to the peer whose HELLO this is.
  for( const LegacyFileTransferRecord& record : std::as_const( m_records ) )
  {
    if( !record.isSend() || record.info.id != request.id )
      continue;
    // In constant time: the per-file secret is the one thing a requester guesses.
    const bool password_matches = record.info.password.size() == request.password.size()
                                  && CRYPTO_memcmp( record.info.password.constData(), request.password.constData(),
                                                    static_cast<std::size_t>( request.password.size() ) ) == 0;
    if( !password_matches )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses the request for legacy file id" << request.id << "-- wrong password";
      break;
    }
    if( record.peerUuid != peer_uuid )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses the request for legacy file id" << request.id << "from"
                             << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) ) << "-- offered to" << qPrintable( record.peerUuid.toString( QUuid::WithoutBraces ) );
      break;
    }
    if( LegacyFileTransferPeer* other = runningPeer( record.messageId, record.peerUuid ) )
    {
      if( other != peer )
      {
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refuses a second request for legacy file id" << request.id << "while one is running";
        break;
      }
    }
    // Requesting first: the grant moves the peer to Transferring (or fails) synchronously.
    emit transferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Requesting );
    if( record.localPath.isEmpty() )
    {
      m_peersAwaitingBytes.insert( keyFor( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send ), peer );
      if( record.isConvertedVoice() )
        emit uploadBytesRequested( record.messageId, record.peerUuid, record.vaultContentHash, true );
      else
        emit uploadBytesRequested( record.messageId, record.peerUuid, record.info.contentSha256, false );
      return;
    }
    peer->grantUpload( record.messageId, record.info, record.localPath );
    return;
  }
  peer->refuseUpload();
}

void LegacyFileTransferServer::grantUploadBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes )
{
  const QPointer<LegacyFileTransferPeer> peer = m_peersAwaitingBytes.take( keyFor( message_id, peer_uuid, FileTransferRecord::Direction::Send ) );
  if( peer.isNull() )
    return; // the connection is gone meanwhile
  const std::optional<LegacyFileTransferRecord> found = record( message_id, peer_uuid, FileTransferRecord::Direction::Send );
  if( !found || bytes.isEmpty() || QCryptographicHash::hash( bytes, QCryptographicHash::Sha256 ) != found->info.contentSha256 )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses the request for message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                           << "-- its bytes are not in the vault";
    emit transferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Send, FileTransferState::Failed );
    peer->refuseUpload();
    return;
  }
  peer->grantUploadBytes( message_id, found->info, bytes );
}

void LegacyFileTransferServer::onPeerStateChanged( LegacyFileTransferPeer* peer, LegacyFileTransferPeer::State state )
{
  if( peer->messageId().isNull() )
    return; // an inbound peer not yet granted has nothing Core knows about

  const FileTransferRecord::Direction direction = peer->direction() == LegacyFileTransferPeer::Direction::Upload ? FileTransferRecord::Direction::Send : FileTransferRecord::Direction::Receive;
  switch( state )
  {
  case LegacyFileTransferPeer::State::Transferring:
    emit transferStateChanged( peer->messageId(), peer->peerUuid(), direction, FileTransferState::Transferring );
    return;
  case LegacyFileTransferPeer::State::Paused:
    emit transferStateChanged( peer->messageId(), peer->peerUuid(), direction, FileTransferState::Paused );
    return;
  case LegacyFileTransferPeer::State::Failed:
    emit transferStateChanged( peer->messageId(), peer->peerUuid(), direction, FileTransferState::Failed );
    return;
  case LegacyFileTransferPeer::State::Canceled:
    remove( peer->messageId(), peer->peerUuid(), direction );
    emit transferStateChanged( peer->messageId(), peer->peerUuid(), direction, FileTransferState::Canceled );
    return;
  case LegacyFileTransferPeer::State::Request:
  case LegacyFileTransferPeer::State::FileHeader:
  case LegacyFileTransferPeer::State::Pausing:
  case LegacyFileTransferPeer::State::Completed:
    return; // Requesting is announced when the transfer starts; Completed comes as transferCompleted()
  }
}

void LegacyFileTransferServer::onPeerCompleted( LegacyFileTransferPeer* peer )
{
  if( peer->messageId().isNull() )
    return;
  const FileTransferRecord::Direction direction = peer->direction() == LegacyFileTransferPeer::Direction::Upload ? FileTransferRecord::Direction::Send : FileTransferRecord::Direction::Receive;
  const QString local_path = peer->localPath();
  remove( peer->messageId(), peer->peerUuid(), direction );
  emit transferCompleted( peer->messageId(), peer->peerUuid(), direction, local_path );
}

void LegacyFileTransferServer::onPeerFinished( LegacyFileTransferPeer* peer )
{
  dropPeer( peer );
}
