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


#include "BridgeSessionEndpoint.h"
#include "Log.h"
#include "PluginBridgeConnection.h"
#include "PluginBridgeServer.h"
#include "PluginBridgeToken.h"
#include "PluginBridgeWords.h"
#include "PluginHostInterface.h"

BridgeSessionEndpoint::BridgeSessionEndpoint( const QUuid& session_id, const QString& plugin_id, const QString& plugin_name, const PluginMode& mode,
                                              PluginHostInterface* host, PluginBridgeServer& server, QObject* parent )
 : QObject( parent ),
   m_sessionId( session_id ),
   m_pluginId( plugin_id ),
   m_pluginName( plugin_name ),
   m_mode( mode ),
   mp_host( host ),
   m_server( server )
{
  setObjectName( QStringLiteral( "BridgeSessionEndpoint" ) );
  m_tokenTimer.setSingleShot( true );
  connect( &m_tokenTimer, &QTimer::timeout, this, [ this ]()
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "no app authenticated for session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) )
                          << "in time -- its token is dead";
    appUnavailable( true );
  } );
}

BridgeSessionEndpoint::~BridgeSessionEndpoint()
{
  // Over first: a local socket may report its disconnect synchronously inside close(), and a half-destroyed endpoint must not
  // take that for its app gone (the subclass's part, and its virtuals, are already gone).
  m_state = AppState::Over;
  m_tokenTimer.stop();
  m_server.withdrawLaunch( m_sessionId, this );
  if( m_connection && !m_connection->isClosed() )
    m_connection->close();
}

void BridgeSessionEndpoint::onStarted( const QList<PluginParticipant>& participants )
{
  m_participants = participants;
  for( const PluginParticipant& participant : participants )
    m_online.insert( participant.userId, participant.userId == mp_host->localUserId() || mp_host->pathTo( participant.userId ).kind != PluginParticipantPath::Kind::None );
  if( m_state == AppState::Attached )
  {
    sendEvent( QStringLiteral( "started" ), sessionFacts() );
    return;
  }
  if( m_state != AppState::Idle )
    return;
  // Held until the app has authenticated: nothing is acked before it can read it.
  mp_host->setDataHeld( true );
  open();
}

QByteArray BridgeSessionEndpoint::expectToken( int timeout_msecs )
{
  QByteArray token = PluginBridgeToken::mint( m_server.tokenSource() );
  expectDigest( PluginBridgeToken::digest( token ), timeout_msecs );
  return token;
}

void BridgeSessionEndpoint::awaitApp( int timeout_msecs )
{
  m_state = AppState::Launching;
  m_server.withdrawLaunch( m_sessionId, this );
  m_tokenTimer.start( timeout_msecs );
}

void BridgeSessionEndpoint::expectDigest( const QByteArray& token_digest, int timeout_msecs )
{
  m_state = AppState::Launching;
  m_server.expectLaunch( m_sessionId, token_digest, this );
  m_tokenTimer.start( timeout_msecs );
}

void BridgeSessionEndpoint::detach( const QString& reason )
{
  if( m_state != AppState::Attached )
    return;
  m_state = AppState::Launching;
  mp_host->setDataHeld( true );
  if( m_connection )
    m_connection->closeWith( reason );
  m_connection = nullptr;
}

QJsonObject BridgeSessionEndpoint::authenticated()
{
  return sessionFacts();
}

SharedImageRefusal BridgeSessionEndpoint::takeImagePiece( const QByteArray& bytes, bool more )
{
  Q_UNUSED( bytes )
  Q_UNUSED( more )
  return SharedImageRefusal::NotOffered;
}

QJsonObject BridgeSessionEndpoint::sessionFacts() const
{
  return QJsonObject{ { "sessionId", m_sessionId.toString( QUuid::WithoutBraces ) },
                      { "localUserId", mp_host->localUserId().toString( QUuid::WithoutBraces ) },
                      { "pluginId", m_pluginId },
                      { "modeId", m_mode.id },
                      { "participants", PluginBridgeWords::participantsToJson( m_participants ) } };
}

bool BridgeSessionEndpoint::isParticipant( const QUuid& user_id ) const
{
  return std::any_of( m_participants.cbegin(), m_participants.cend(), [ &user_id ]( const PluginParticipant& participant ) { return participant.userId == user_id; } );
}

void BridgeSessionEndpoint::attach( PluginBridgeConnection* connection )
{
  m_tokenTimer.stop();
  m_connection = connection;
  m_state = AppState::Attached;
  // Back-pressure: data the app cannot take yet stays in the host, unacked, until it has read enough.
  connect( connection, &PluginBridgeConnection::drained, this, [ this ]()
  {
    if( m_state == AppState::Attached )
      mp_host->setDataHeld( false );
  } );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "app attached for session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
  // State is sent as it is now, never queued; then what the host held for the app, in order.
  sendEvent( QStringLiteral( "started" ), sessionFacts() );
  const QUuid local_user_id = mp_host->localUserId();
  for( const PluginParticipant& participant : std::as_const( m_participants ) )
  {
    if( participant.userId == local_user_id )
      continue;
    const QString id = participant.userId.toString( QUuid::WithoutBraces );
    sendEvent( QStringLiteral( "path" ), QJsonObject{ { "participant", id }, { "path", PluginBridgeWords::pathToJson( mp_host->pathTo( participant.userId ) ) } } );
    sendEvent( QStringLiteral( "presence" ), QJsonObject{ { "participant", id }, { "online", m_online.value( participant.userId ) } } );
  }
  mp_host->setDataHeld( false ); // the held data now comes through onDataReceived(), acked one by one
}

void BridgeSessionEndpoint::onConnectionClosed( PluginBridgeConnection* connection )
{
  if( m_state != AppState::Attached || connection != m_connection )
    return; // Over included: nothing more is sent, and a dying endpoint is not "gone"
  connectionLost();
}

void BridgeSessionEndpoint::connectionLost()
{
  // Every way the attached app's connection ends comes here, so onAppGone() -- a page's resume window -- is never skipped.
  m_connection = nullptr;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "the app of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "is gone";
  onAppGone();
}

void BridgeSessionEndpoint::onAppGone()
{
  appUnavailable( false );
}

void BridgeSessionEndpoint::appUnavailable( bool never_came )
{
  if( m_state == AppState::Gone || m_state == AppState::Over )
    return;
  m_state = AppState::Gone;
  m_tokenTimer.stop();
  m_server.withdrawLaunch( m_sessionId, this );
  mp_host->setDataHeld( true );

  const QString name = m_pluginName;
  const QString text = unavailableText( never_came );

  // Queued: suspending or ending deletes this object, which may be deep inside its own connection's slot right now.
  QMetaObject::invokeMethod( this, [ this, name, text ]()
  {
    PluginHostInterface* host = mp_host;
    const bool persistent = m_mode.persistent;
    host->notify( name, text );
    if( persistent )
      host->suspend(); // deletes this object
    else
      host->end( PluginSessionControlPayload::Reason::Error ); // deletes this object
  }, Qt::QueuedConnection );
}

void BridgeSessionEndpoint::onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes )
{
  // Whatever this call does not write, it holds: the host sees the hold when the call returns, and keeps the datum unacked.
  if( m_state != AppState::Attached || !m_connection || m_connection->isClosed() )
  {
    if( m_state == AppState::Attached )
      connectionLost(); // closed, its closed() still queued: the app is gone -- and may come back, if the endpoint allows it
    mp_host->setDataHeld( true );
    return;
  }
  const QJsonObject event{ { "event", "data" },
                           { "data", QJsonObject{ { "from", from.toString( QUuid::WithoutBraces ) },
                                                  { "sequence", static_cast<qint64>( sequence ) },
                                                  { "bytes", QString::fromLatin1( bytes.toBase64() ) } } } };
  switch( m_connection->tryWriteMessage( event ) )
  {
  case PluginBridgeConnection::WriteResult::Written:
    return;
  case PluginBridgeConnection::WriteResult::Busy:
    mp_host->setDataHeld( true ); // released on drained()
    return;
  case PluginBridgeConnection::WriteResult::Closed:
    connectionLost();
    mp_host->setDataHeld( true );
    return;
  case PluginBridgeConnection::WriteResult::OverMessageBound:
    // It will never fit, held or not: a peer's plugin sent more than the SDK's maxDataBytes. Counted, and taken (acked) --
    // holding it would stop every datum behind it for good.
    m_server.countOversize();
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "datum" << sequence << "for session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) )
                           << "is over the message bound -- dropped";
    return;
  }
}

void BridgeSessionEndpoint::onParticipantPresenceChanged( const QUuid& participant, bool online )
{
  m_online.insert( participant, online );
  sendEvent( QStringLiteral( "presence" ), QJsonObject{ { "participant", participant.toString( QUuid::WithoutBraces ) }, { "online", online } } );
}

void BridgeSessionEndpoint::onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path )
{
  sendEvent( QStringLiteral( "path" ), QJsonObject{ { "participant", participant.toString( QUuid::WithoutBraces ) }, { "path", PluginBridgeWords::pathToJson( path ) } } );
}

void BridgeSessionEndpoint::onDeliveryFailed( quint32 sequence )
{
  sendEvent( QStringLiteral( "deliveryFailed" ), QJsonObject{ { "sequence", static_cast<qint64>( sequence ) } } );
}

void BridgeSessionEndpoint::onLiveChannelReady()
{
  // Never called: a bridge mode cannot ask for the channel (PluginManifestFile refuses it).
}

void BridgeSessionEndpoint::onLiveChannelClosed()
{
}

void BridgeSessionEndpoint::onSuspended()
{
  finish( QStringLiteral( "suspended" ), QJsonObject() );
}

void BridgeSessionEndpoint::onEnded( PluginSessionControlPayload::Reason reason )
{
  finish( QStringLiteral( "ended" ), QJsonObject{ { "reason", PluginBridgeWords::reasonWord( reason ) } } );
}

void BridgeSessionEndpoint::finish( const QString& event_name, const QJsonObject& data )
{
  sendEvent( event_name, data );
  m_state = AppState::Over;
  m_tokenTimer.stop();
  m_server.withdrawLaunch( m_sessionId, this );
  if( m_connection )
    m_connection->close(); // after the event: flushed first, then the end the app exits on
}

void BridgeSessionEndpoint::sendEvent( const QString& name, const QJsonObject& data )
{
  if( m_state != AppState::Attached || !m_connection )
    return;
  if( !m_connection->writeMessage( QJsonObject{ { "event", name }, { "data", data } } ) && !m_connection->isClosed() )
  {
    m_server.countOversize();
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "event" << name << "for session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) )
                           << "is over the message bound -- dropped";
  }
}
