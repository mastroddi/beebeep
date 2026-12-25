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

#include "LegacyManager.h"
#include "CircleSight.h"
#include "LegacyFileTransferConfig.h"
#include "LegacyFileTransferServer.h"
#include "LegacyConnection.h"
#include "Log.h"

#include <QDateTime>

#include <algorithm>
#include <utility>

LegacyManager::LegacyManager( const LegacyConnectionSocketConfig& config, const QUuid& default_group_uuid, QObject* parent )
 : QObject( parent ),
   m_config( config ),
   m_defaultGroupUuid( default_group_uuid )
{
  setObjectName( "LegacyManager" );
  setOwnInstallation( QString() );
  m_directory.setSharedAccountsListener( [ this ]( const QList<QUuid>& account_uuids ) { emit sharedAccountsKnown( account_uuids ); } );
  m_directory.setOnlineProbe( [ this ]( const QUuid& user_uuid )
  {
    return std::ranges::any_of( m_connections, [ &user_uuid ]( const LegacyConnection* connection ) { return connection->peerUuid() == user_uuid; } );
  } );
}

LegacyManager::~LegacyManager()
{
  stop();
}

void LegacyManager::setListenPort( quint16 listen_port ) noexcept
{
  m_config.localHello.listenerPort = listen_port;
}

void LegacyManager::setDirectoryDatabase( const QString& database_path, const QByteArray& database_password )
{
  m_directoryDatabasePath = database_path;
  m_directoryDatabasePassword = database_password;
}

void LegacyManager::setAddressRetention( const KnownAddressRetention& retention, const QDateTime& now )
{
  m_directory.setAddressRetention( retention, now );
}

void LegacyManager::setOwnInstallation( const QString& user_hash )
{
  m_directory.setLocalUser( m_config.localUuid, m_config.localHello.nickname, user_hash );
}

void LegacyManager::setSavedUserNames( const QHash<QUuid, QString>& names )
{
  m_directory.setSavedUserNames( names );
}

void LegacyManager::openDirectory()
{
  if( m_directoryDatabasePath.isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "has no legacy database path -- the directory runs in memory only";
    return;
  }

  m_directory.open( m_directoryDatabasePath, m_directoryDatabasePassword );
  const QList<QUuid> old_generation_peer_uuids = m_directory.oldGenerationPeerUuids();
  if( !old_generation_peer_uuids.isEmpty() )
    emit savedOldGenerationPeersLoaded( old_generation_peer_uuids );
  if( !m_directory.leftToNobody().isEmpty() )
    emit savedUsersLeftToNobody( m_directory.leftToNobody() );
  if( !m_directory.addresses().isEmpty() )
    emit savedAddressesLoaded( m_directory.addresses() );
}

bool LegacyManager::snapshotDirectoryInto( const QString& target_path )
{
  LegacyDatabase* database = m_directory.database();
  if( database == nullptr )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "has no open legacy database to copy";
    return false;
  }
  return database->snapshotInto( target_path );
}

qsizetype LegacyManager::notReadyFrom( const QHostAddress& host ) const
{
  const qsizetype connections = std::ranges::count_if( m_connections, [ &host ]( const LegacyConnection* connection )
  {
    return !connection->isReadyForUse() && NetworkAddress::normalizedHostAddress( connection->networkAddress().hostAddress() ) == host;
  } );
  return connections + ( mp_fileTransferServer ? mp_fileTransferServer->pendingFrom( host ) : 0 );
}

qsizetype LegacyManager::notReadyInboundCount() const
{
  const qsizetype connections = std::ranges::count_if( m_connections, []( const LegacyConnection* connection )
  {
    return connection->isServerSocket() && !connection->isReadyForUse();
  } );
  return connections + ( mp_fileTransferServer ? mp_fileTransferServer->pendingCount() : 0 );
}

void LegacyManager::setFileTransferAdmission( LegacyFileTransferServer::Admission admission )
{
  m_fileTransferAdmission = std::move( admission );
  if( mp_fileTransferServer )
    mp_fileTransferServer->setAdmission( m_fileTransferAdmission );
}

void LegacyManager::setFileTransferDownloadFolder( const QString& download_folder_path )
{
  m_fileTransferDownloadFolderPath = download_folder_path;
  if( mp_fileTransferServer )
    mp_fileTransferServer->setDownloadFolderPath( download_folder_path );
}

void LegacyManager::startFileTransfer()
{
  if( !mp_fileTransferServer )
  {
    LegacyFileTransferConfig config;
    config.socketConfig = m_config;
    config.peerUuidOf = [ this ]( const LegacyHello& hello ) { return m_directory.userUuid( LegacyDirectory::recordOf( hello ) ); };
    config.downloadFolderPath = m_fileTransferDownloadFolderPath;
    mp_fileTransferServer = new LegacyFileTransferServer( config, this );
    mp_fileTransferServer->setAdmission( m_fileTransferAdmission );
    connect( mp_fileTransferServer, &LegacyFileTransferServer::transferStateChanged, this, &LegacyManager::fileTransferStateChanged );
    connect( mp_fileTransferServer, &LegacyFileTransferServer::transferProgress, this, &LegacyManager::fileTransferProgress );
    connect( mp_fileTransferServer, &LegacyFileTransferServer::transferCompleted, this, &LegacyManager::fileTransferCompleted );
    connect( mp_fileTransferServer, &LegacyFileTransferServer::transferReceivedInMemory, this, &LegacyManager::fileReceivedInMemory );
    connect( mp_fileTransferServer, &LegacyFileTransferServer::uploadBytesRequested, this, &LegacyManager::fileUploadBytesRequested );
  }

  mp_fileTransferServer->setDatabase( m_directory.database() );
  mp_fileTransferServer->loadPersisted();
  if( !mp_fileTransferServer->start() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "legacy file transfers are unavailable: no port could be bound";
}

void LegacyManager::departPresence()
{
  if( !mp_fileTransferServer )
    return;

  mp_fileTransferServer->stop();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dark after the Bye -- the legacy file transfer port closed until the resume";
}

void LegacyManager::returnPresence()
{
  if( !mp_fileTransferServer )
    return;

  if( !mp_fileTransferServer->start() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "legacy file transfers are unavailable after the resume: no port could be bound";
}

QList<VNumber> LegacyManager::closeEverythingWith( const QUuid& peer_uuid )
{
  QList<LegacyConnection*> to_close;
  for( LegacyConnection* connection : std::as_const( m_connections ) )
  {
    if( connection->peerUuid() == peer_uuid )
      to_close.append( connection );
  }
  QList<VNumber> closed_ready;
  for( LegacyConnection* connection : std::as_const( to_close ) )
  {
    if( connection->isReadyForUse() && !closed_ready.contains( connection->userId() ) )
      closed_ready.append( connection->userId() );
    closeAndForget( connection, false );
  }
  if( mp_fileTransferServer != Q_NULLPTR )
    mp_fileTransferServer->cancelEverythingWith( peer_uuid );
  if( !to_close.isEmpty() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "closed" << to_close.size() << "BeeBEEP 5 connection(s) presenting"
                           << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) ) << "-- that identity proved itself natively";
  return closed_ready;
}

void LegacyManager::noteNativePeer( const QUuid& peer_uuid )
{
  // Not met natively before: maybe the 5.x of a row we have, upgraded.
  const std::optional<LegacyUserRecord> known = m_directory.user( peer_uuid );
  const QUuid old_row_uuid = !known || !known->isNewGeneration ? m_directory.otherRowOfInstallation( peer_uuid ) : QUuid();
  m_directory.noteNativePeer( peer_uuid );
  if( !old_row_uuid.isNull() )
    emit upgradedInstallationMet( peer_uuid, old_row_uuid );
}

void LegacyManager::partInstallation( const QUuid& peer_uuid )
{
  m_directory.partInstallation( peer_uuid );
}

void LegacyManager::noteNativeAccount( const QUuid& peer_uuid, const QString& account_name, const QString& domain_name )
{
  m_directory.noteNativeAccount( peer_uuid, account_name, domain_name );
}

void LegacyManager::noteUserName( const QUuid& user_uuid, const QString& name )
{
  m_directory.noteUserName( user_uuid, name );
}

void LegacyManager::forgetAddress( const NetworkAddress& network_address )
{
  m_directory.forgetAddress( network_address );
}

LegacyConnection* LegacyManager::adoptInbound( qintptr socket_descriptor )
{
  LegacyConnection* connection = createConnection();
  connection->initSocket( socket_descriptor );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "adopted an inbound legacy connection from" << qPrintable( connection->networkAddress().toString() );
  return connection;
}

void LegacyManager::connectTo( const NetworkAddress& network_address, const CircleList& last_declared )
{
  if( hasConnectionTo( network_address ) )
    return;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing legacy peer at" << qPrintable( network_address.toString() );
  LegacyConnection* connection = createConnection();
  connection->setPeerCirclesLastDeclared( last_declared );
  connection->connectToNetworkAddress( network_address );
}

void LegacyManager::setLocalCircles( const CircleList& circles )
{
  if( circles == m_config.localCircles )
    return;

  m_config.localCircles = circles;
  m_config.localHello.workgroups = LegacyCodec::workgroupsFromCircles( circles );
  if( mp_fileTransferServer )
    mp_fileTransferServer->setLocalCircles( circles );

  const QList<LegacyConnection*> connections = m_connections;
  for( LegacyConnection* connection : connections )
  {
    if( !connection->isHandshakeCompleted()
        || CircleSight::accepts( CircleSight::Facts{ circles }, CircleSight::Facts{ LegacyCodec::circlesFromWorkgroups( connection->peerHello().workgroups ) } ) )
      continue;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closes legacy peer" << qPrintable( connection->networkAddress().toString() )
                         << "out of sight: our new circles do not accept its workgroups" << connection->peerHello().workgroups;
    closeAndForget( connection, true );
    emit linkEndedOutOfSight( false );
  }
}

bool LegacyManager::hasConnectionTo( const NetworkAddress& network_address ) const
{
  for( const LegacyConnection* connection : m_connections )
  {
    const bool is_live = connection->state() == QAbstractSocket::ConnectedState || connection->state() == QAbstractSocket::ConnectingState
                         || connection->state() == QAbstractSocket::HostLookupState;
    if( is_live && connection->networkAddress() == network_address )
      return true;
  }
  return false;
}

LegacyConnection* LegacyManager::createConnection()
{
  LegacyConnection* connection = new LegacyConnection( m_config, m_defaultGroupUuid, m_directory, mp_fileTransferServer, this );
  m_connections.append( connection );
  connect( connection, &LegacyConnection::identityAnnounced, this, &LegacyManager::onIdentityAnnounced );
  connect( connection, &LegacyConnection::newMessage, this, &LegacyManager::newMessage );
  connect( connection, &QAbstractSocket::disconnected, this, &LegacyManager::onConnectionClosed );
  // A dial that never connects (peer offline, host unreachable) emits no disconnected() at all.
  connect( connection, &QAbstractSocket::errorOccurred, this, &LegacyManager::onConnectionClosed );
  connect( connection, &LegacyConnectionSocket::abortRequest, this, &LegacyManager::onConnectionClosed );
  return connection;
}

void LegacyManager::removeConnection( LegacyConnection* connection )
{
  closeAndForget( connection, false );
}

void LegacyManager::closeAndForget( LegacyConnection* connection, bool announce_disconnect )
{
  if( !m_connections.removeOne( connection ) )
    return;

  const bool was_ready = connection->isReadyForUse();
  const VNumber user_id = connection->userId();
  const QUuid peer_uuid = connection->peerUuid();
  if( !peer_uuid.isNull() && std::ranges::none_of( m_connections, [ &peer_uuid ]( const LegacyConnection* other ) { return other->peerUuid() == peer_uuid; } ) )
    m_directory.releaseClaim( peer_uuid );

  // Unsubscribed first: abortConnection() may emit disconnected() synchronously.
  connection->disconnect( this );
  connection->abortConnection();
  connection->deleteLater();

  if( announce_disconnect && was_ready )
    emit peerDisconnected( user_id );
}

bool LegacyManager::sendMessage( VNumber user_id, const Message& message )
{
  for( LegacyConnection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() == user_id && connection->isReadyForUse() )
      return connection->sendMessage( message );
  }
  return false;
}

void LegacyManager::disconnectPeer( VNumber user_id )
{
  for( LegacyConnection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() == user_id )
    {
      closeAndForget( connection, true );
      return;
    }
  }
}

void LegacyManager::disconnectAllPeers()
{
  const QList<LegacyConnection*> connections = m_connections;
  for( LegacyConnection* connection : connections )
    closeAndForget( connection, true );
}

void LegacyManager::stop()
{
  const QList<LegacyConnection*> connections = m_connections;
  for( LegacyConnection* connection : connections )
    closeAndForget( connection, false );
  if( mp_fileTransferServer )
    mp_fileTransferServer->stop();
  m_directory.close();
}

void LegacyManager::onTickEvent()
{
  // Snapshot: a tick can end in abortRequest(), which removes the connection.
  const QList<LegacyConnection*> connections = m_connections;
  for( LegacyConnection* connection : connections )
  {
    if( m_connections.contains( connection ) )
      connection->onTickEvent();
  }
  if( mp_fileTransferServer )
    mp_fileTransferServer->onTickEvent();
}

void LegacyManager::onIdentityAnnounced( const QUuid& peer_uuid )
{
  LegacyConnection* connection = qobject_cast<LegacyConnection*>( sender() );
  if( connection )
    emit identityResolutionRequested( peer_uuid, connection, connection->networkAddress() );
}

void LegacyManager::resolveIdentity( LegacyConnection* connection, VNumber user_id )
{
  if( !m_connections.contains( connection ) )
    return; // closed while Core was answering

  if( user_id == ID_INVALID )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Core refused legacy peer" << qPrintable( connection->networkAddress().toString() );
    removeConnection( connection );
    return;
  }

  LegacyUserRecord seen_user = LegacyDirectory::recordOf( connection->peerHello() );
  seen_user.lastSeenAt = QDateTime::currentDateTimeUtc();
  for( LegacyConnection* other : std::as_const( m_connections ) )
  {
    if( other != connection && other->isReadyForUse() && other->userId() == user_id )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "already connected to legacy user id" << user_id << "-- closing the newer connection";
      removeConnection( connection );
      return;
    }
  }

  if( m_directory.isAnotherInstallation( seen_user, connection->peerUuid() ) )
  {
    qCInfo( lcNetwork ) << qPrintable( objectName() ) << "legacy user id" << user_id
                        << "comes with another installation than the one known, or one not known any more: a 5.x reinstalled looks the same as a second computer -- what waits for the user is not sent";
    emit savedUsersLeftToNobody( { connection->peerUuid() } ); // before peerConnected(): what waits was written to somebody else
  }
  m_directory.noteHello( seen_user );

  // Kept to be dialed at the next start: a 5.x is never dialed from what is only heard.
  KnownAddress address;
  address.userUuid = connection->peerUuid();
  address.networkAddress = connection->networkAddress();
  address.lastConnectedAt = seen_user.lastSeenAt;
  m_directory.noteAddress( address );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy peer" << qPrintable( connection->networkAddress().toString() )
                       << "ready for use as user id" << user_id;
  // **Deliberately in this order**: peerAddressConfirmed() first, so Core marks
  // the user legacy before any of its messages -- the HELLO's preferences carry
  // its workgroups as circles, which Core keeps only from a peer it knows as a
  // 5.x; then the queue the connection held for the identity; then online.
  emit peerAddressConfirmed( user_id, connection->networkAddress(), connection->peerHello().protocolVersion >= LegacyCodec::c_receivedProtocolVersion );
  connection->setReadyForUse( user_id );
  emit peerConnected( user_id, NetworkAddress(), !connection->isServerSocket() );
}

void LegacyManager::onConnectionClosed()
{
  LegacyConnection* connection = qobject_cast<LegacyConnection*>( sender() );
  if( !connection )
    return;

  // The socket's own reason when it has one: a dial that never connected says why (refused, no route, a system's permission).
  if( connection->error() != QAbstractSocket::UnknownSocketError )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy connection to" << qPrintable( connection->networkAddress().toString() ) << "closed --"
                         << qPrintable( connection->errorString() ) << ( connection->isHandshakeCompleted() ? "" : "(before the handshake)" );
  else
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy connection to" << qPrintable( connection->networkAddress().toString() ) << "closed";
  const NetworkAddress network_address = connection->networkAddress();
  if( connection->isRefusedOutOfSight() )
  {
    closeAndForget( connection, true );
    emit linkEndedOutOfSight( false );
    return;
  }

  // A HELLO that was a 5.x's in every respect but the network password's
  // hash: still a 5.x, not an address gone native. Its saved row is kept,
  // and the owner decides when it is dialed again.
  if( connection->isRefusedForPassword() )
  {
    const bool was_dialed = !connection->isServerSocket();
    closeAndForget( connection, true );
    if( was_dialed )
      emit outboundRefusedForPassword( network_address );
    else
      emit inboundRefusedForPassword( network_address );
    return;
  }

  // An abort right after our HELLO: what an old client filtering by its
  // workgroups does to a peer sharing none of them -- out of its sight, as
  // far as what it last declared says, not an address gone native.
  const bool refused_outbound_handshake = !connection->isServerSocket() && connection->reachedPeer() && !connection->isHandshakeCompleted();
  const CircleList& last_declared = connection->peerCirclesLastDeclared();
  if( refused_outbound_handshake && !last_declared.isEmpty() && !m_config.localCircles.shares( last_declared ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy peer" << qPrintable( network_address.toString() )
                         << "aborted right after our HELLO, sharing none of our circles -- out of its sight, its address kept";
    closeAndForget( connection, true );
    emit linkEndedOutOfSight( true );
    return;
  }

  // Closed before a single byte: no BeeBEEP 6 does that (it answers an old HELLO with its Bye), a 5.x quitting in
  // that second does. Kept as a 5.x and left to the next dial; nothing natively.
  if( refused_outbound_handshake && !connection->receivedAnyByte() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy address" << qPrintable( network_address.toString() )
                         << "closed before a byte: kept as a 5.x, left to the next dial";
    closeAndForget( connection, true );
    return;
  }

  const bool retry_natively = refused_outbound_handshake;
  closeAndForget( connection, true );

  if( retry_natively )
  {
    m_directory.forgetAddress( network_address );
    emit outboundHandshakeRefused( network_address );
  }
}
