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


#include "PluginBridgeServer.h"
#include "BridgeSessionEndpoint.h"
#include "FirstPipeInstance.h"
#include "LocalSocketPath.h"
#include "Log.h"
#include "LogText.h"
#include "NetworkStats.h"
#include "PluginBridgeConnection.h"
#include "PluginBridgeStreamConnection.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "PluginBridgeWebSocketConnection.h"
#endif
#include "PluginBridgeWords.h"
#include "PluginHostInterface.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QRandomGenerator>

#include <algorithm>
#include <limits>

namespace
{

constexpr auto c_serverNamePrefix = "beebeep-plugins-";

// What a data event's JSON adds around its base64 bytes, with room to spare: maxDataBytes() keeps it out of the line bound.
constexpr qint64 c_eventEnvelopeBytes = 512;

QJsonObject makeOk( const QJsonObject& data = QJsonObject() )
{
  return QJsonObject{ { "ok", true }, { "data", data } };
}

QJsonObject makeError( const QString& message )
{
  return QJsonObject{ { "ok", false }, { "error", message } };
}

QUuid uuidField( const QJsonObject& request, const char* name )
{
  return QUuid::fromString( request.value( QLatin1String( name ) ).toString() );
}

} // anonymous namespace

PluginBridgeServer::PluginBridgeServer( NetworkStats& stats, ConfigSource config_source, QObject* parent )
 : QObject( parent ),
   m_stats( stats ),
   m_configSource( std::move( config_source ) ),
   m_tokenSource( PluginBridgeToken::systemSource() )
{
  setObjectName( QStringLiteral( "PluginBridgeServer" ) );
  registerCommands();
}

PluginBridgeServer::~PluginBridgeServer()
{
  // The sessions go before this (the loader unregisters the plugins first); their connections are children.
  for( PluginBridgeConnection* connection : std::as_const( m_connections ) )
    connection->disconnect( this );
}

QString PluginBridgeServer::localServerNameFor( const QString& data_folder )
{
#if defined( Q_OS_WIN )
  // One namespace for every account: a name nobody can work out beforehand, so nobody makes it first. The app reads it from its launch.
  Q_UNUSED( data_folder )
  QByteArray random_bits( 16, Qt::Uninitialized );
  QRandomGenerator::system()->fillRange( reinterpret_cast<quint32*>( random_bits.data() ), random_bits.size() / 4 );
  return QLatin1String( c_serverNamePrefix ) + QLatin1String( random_bits.toHex() );
#else
  const QString canonical = QFileInfo( data_folder ).canonicalFilePath();
  const QByteArray hash = QCryptographicHash::hash( ( canonical.isEmpty() ? data_folder : canonical ).toUtf8(), QCryptographicHash::Md5 );
  const QString name = QLatin1String( c_serverNamePrefix ) + QLatin1String( hash.toHex() );
#if defined( Q_OS_UNIX )
  // The user's private runtime directory (0700): nobody else can squat the name there, or even see it.
  // A path that does not fit goes to Qt's default place (the token guards it there).
  const QString runtime_folder = LocalSocketPath::runtimeFolder();
  const QString full_path = QDir( runtime_folder ).filePath( name );
  if( !runtime_folder.isEmpty() && LocalSocketPath::fits( full_path ) )
    return full_path;
#endif
  return name;
#endif
}

void PluginBridgeServer::setLocalServerName( const QString& name )
{
  m_localServerName = name;
}

void PluginBridgeServer::setTokenSource( PluginBridgeToken::ByteSource source )
{
  m_tokenSource = std::move( source );
}

PluginConfig PluginBridgeServer::config() const
{
  return m_configSource ? m_configSource() : PluginConfig();
}

bool PluginBridgeServer::ensureListening()
{
  if( mp_localServer == nullptr )
  {
    mp_localServer = new QLocalServer( this );
    mp_localServer->setSocketOptions( QLocalServer::UserAccessOption );
    connect( mp_localServer, &QLocalServer::newConnection, this, [ this ]()
    {
      while( mp_localServer->hasPendingConnections() )
        accept( mp_localServer->nextPendingConnection() );
    } );
  }
  if( !mp_localServer->isListening() )
  {
    if( m_localServerName.isEmpty() )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "has no local server name -- not listening";
      return false;
    }
#if defined( Q_OS_WIN )
    // The pipe's first instance is ours, with this user alone in its descriptor, before QLocalServer adds its own under it.
    static const QString pipe_prefix = QStringLiteral( "\\\\.\\pipe\\" );
    mp_firstInstance = std::make_unique<FirstPipeInstance>();
    QString first_error;
    if( !mp_firstInstance->take( m_localServerName.startsWith( pipe_prefix ) ? m_localServerName : pipe_prefix + m_localServerName, &first_error ) )
    {
      mp_firstInstance.reset();
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "does not listen:" << first_error << "-- no app is launched";
      return false;
    }
#endif
    const bool listening = mp_localServer->listen( m_localServerName );
#if defined( Q_OS_WIN )
    mp_firstInstance.reset(); // QLocalServer's instances keep the name, under the descriptor ours gave it
#endif
    if( !listening )
    {
      // Unix: a socket file left by a crash of ours (the name is per data folder, and one instance owns a data folder) is
      // removed and the listen tried once more; another user's cannot be removed, and then nothing is launched -- an app is
      // never pointed at a socket that is not ours. Windows: the name is new each run and taken first above, so nothing of an
      // earlier run is left to remove: no second try.
#if defined( Q_OS_WIN )
      const bool retried = false;
#else
      QLocalServer::removeServer( m_localServerName );
      const bool retried = mp_localServer->listen( m_localServerName );
#endif
      if( !retried )
      {
        qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot listen on" << LogText::ownPath( m_localServerName ) << "--" << mp_localServer->errorString();
        return false;
      }
    }
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "listening on" << mp_localServer->fullServerName();
  }

  const int tcp_port = config().bridgeTcpPort;
  if( tcp_port > 0 && mp_tcpServer == nullptr )
  {
    mp_tcpServer = new QTcpServer( this );
    connect( mp_tcpServer, &QTcpServer::newConnection, this, [ this ]()
    {
      while( mp_tcpServer->hasPendingConnections() )
        accept( mp_tcpServer->nextPendingConnection() );
    } );
    // Loopback only; the fixed port when free, else an ephemeral one (a second instance on the machine), as the live channel does.
    if( !mp_tcpServer->listen( QHostAddress::LocalHost, static_cast<quint16>( tcp_port ) ) && !mp_tcpServer->listen( QHostAddress::LocalHost, 0 ) )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot listen on 127.0.0.1 --" << mp_tcpServer->errorString() << "-- the local socket only";
      delete mp_tcpServer;
      mp_tcpServer = nullptr;
    }
    else
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "listening on 127.0.0.1 port" << mp_tcpServer->serverPort();
  }
  return true;
}

bool PluginBridgeServer::isListening() const
{
  return mp_localServer != nullptr && mp_localServer->isListening();
}

QString PluginBridgeServer::endpoint() const
{
  if( mp_tcpServer != nullptr && mp_tcpServer->isListening() )
    return QStringLiteral( "tcp:127.0.0.1:%1" ).arg( mp_tcpServer->serverPort() );
  return isListening() ? mp_localServer->fullServerName() : m_localServerName;
}

void PluginBridgeServer::expectLaunch( const QUuid& session_id, const QByteArray& token_digest, BridgeSessionEndpoint* endpoint )
{
  m_expected.insert( session_id, Expectation{ token_digest, endpoint } );
}

void PluginBridgeServer::withdrawLaunch( const QUuid& session_id, const BridgeSessionEndpoint* endpoint )
{
  const auto it = m_expected.constFind( session_id );
  if( it != m_expected.constEnd() && ( it->endpoint == endpoint || it->endpoint.isNull() ) )
    m_expected.remove( session_id );
}

void PluginBridgeServer::countLaunch( bool started )
{
  if( started )
    m_stats.notePluginBridgeLaunch();
  else
    m_stats.notePluginBridgeLaunchFailed();
}

void PluginBridgeServer::countMiniAppResume()
{
  m_stats.noteMiniAppResumes();
}

void PluginBridgeServer::countOversize()
{
  m_stats.notePluginBridgeOversize();
}

qint64 PluginBridgeServer::maxDataBytes() const
{
  return std::max<qint64>( 0, ( config().bridgeMaxLineBytes - c_eventEnvelopeBytes ) / 4 * 3 );
}

int PluginBridgeServer::pendingConnections() const
{
  return static_cast<int>( std::count_if( m_connections.cbegin(), m_connections.cend(),
                                          []( const PluginBridgeConnection* connection ) { return !connection->isBound() && !connection->isClosed(); } ) );
}

void PluginBridgeServer::accept( QIODevice* socket )
{
  if( socket == nullptr )
    return;
  const PluginConfig current = config();
  adopt( new PluginBridgeStreamConnection( socket, current.bridgeMaxLineBytes, current.bridgeMaxBufferedBytes, current.bridgeAuthTimeoutSecs * 1000, this ) );
}

#if defined( BEEBEEP_USE_MINI_APPS )
void PluginBridgeServer::acceptWebSocket( QWebSocket* socket )
{
  if( socket == nullptr )
    return;
  const PluginConfig current = config();
  adopt( new PluginBridgeWebSocketConnection( socket, current.bridgeMaxLineBytes, current.bridgeMaxBufferedBytes, current.bridgeAuthTimeoutSecs * 1000, this ) );
}
#endif

void PluginBridgeServer::adopt( PluginBridgeConnection* connection )
{
  if( pendingConnections() >= config().bridgeMaxPendingConnections )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "too many connections waiting for their auth -- one more closed at once";
    m_stats.notePluginBridgeAuthFailed();
    connection->close();
    connection->deleteLater();
    return;
  }
  m_connections.append( connection );
  connect( connection, &PluginBridgeConnection::messageReceived, this, [ this, connection ]( const QByteArray& message ) { onMessage( connection, message ); } );
  connect( connection, &PluginBridgeConnection::authTimedOut, this, [ this, connection ]() { refuse( connection, QStringLiteral( "not authenticated" ) ); } );
  connect( connection, &PluginBridgeConnection::closed, this, [ this, connection ]()
  {
    m_connections.removeAll( connection );
    if( BridgeSessionEndpoint* endpoint = connection->endpoint() )
      endpoint->onConnectionClosed( connection );
    connection->deleteLater();
  } );
  // The protocol, never the application's version: an unauthenticated local connector learns only that a bridge is here.
  connection->writeMessage( QJsonObject{ { "bridge", QStringLiteral( "BeeBEEP plugin bridge" ) }, { "protocol", c_protocolVersion } } );
}

void PluginBridgeServer::refuse( PluginBridgeConnection* connection, const QString& why )
{
  m_stats.notePluginBridgeAuthFailed();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refusing a connection --" << why;
  connection->writeMessage( makeError( why ) );
  connection->close();
}

void PluginBridgeServer::onMessage( PluginBridgeConnection* connection, const QByteArray& message )
{
  if( connection->isClosed() )
    return;
  QJsonParseError parse_error{};
  const QJsonDocument document = QJsonDocument::fromJson( message, &parse_error );
  const bool well_formed = parse_error.error == QJsonParseError::NoError && document.isObject() && document.object().value( "cmd" ).isString();

  // Before the auth: `auth`, once, and nothing else -- anything else, or a failed auth, closes the connection.
  if( !connection->isBound() )
  {
    if( !well_formed || document.object().value( "cmd" ).toString() != QLatin1String( "auth" ) )
    {
      refuse( connection, QStringLiteral( "not authenticated" ) );
      return;
    }
    authenticate( connection, document.object() );
    return;
  }

  QJsonObject reply;
  if( !well_formed )
    reply = makeError( parse_error.error != QJsonParseError::NoError || !document.isObject() ? QStringLiteral( "malformed JSON" ) : QStringLiteral( "missing field: cmd" ) );
  else
  {
    const QJsonObject request = document.object();
    reply = m_commands.dispatch( request.value( "cmd" ).toString(), request, connection );
  }
  connection->writeMessage( reply );
}

void PluginBridgeServer::authenticate( PluginBridgeConnection* connection, const QJsonObject& request )
{
  const QUuid session_id = uuidField( request, "sessionId" );
  const QByteArray token = request.value( "token" ).toString().toLatin1();
  const auto it = m_expected.constFind( session_id );
  // One comparison whatever failed before it, so the refusal's time says nothing about which part was wrong.
  const bool known = !session_id.isNull() && it != m_expected.constEnd() && !it->endpoint.isNull();
  const bool matches = PluginBridgeToken::matches( token, known ? it->tokenDigest : QByteArray( PluginBridgeToken::c_tokenBytes, '\0' ) );
  if( !known || !matches )
  {
    refuse( connection, QStringLiteral( "not authenticated" ) );
    return;
  }

  // Consumed: one token opens one connection, and a second connect with it finds nothing to match.
  BridgeSessionEndpoint* endpoint = it->endpoint.data();
  m_expected.remove( session_id );
  connection->bindTo( session_id, endpoint );
  m_stats.notePluginBridgeConnection();
  QJsonObject facts = endpoint->authenticated();
  facts.insert( "protocol", c_protocolVersion );
  facts.insert( "maxDataBytes", maxDataBytes() );
  connection->writeMessage( makeOk( facts ) );
  endpoint->attach( connection );
}

QJsonObject PluginBridgeServer::guard( const QString& name, const QJsonObject& request, PluginBridgeConnection* connection )
{
  Q_UNUSED( name )
  // The one rule of every command: a connection names only its own session, and in it only that session's participants.
  if( uuidField( request, "sessionId" ) != connection->sessionId() )
  {
    m_stats.notePluginBridgeCommandRefused();
    return makeError( QStringLiteral( "foreign session" ) );
  }
  const BridgeSessionEndpoint* endpoint = connection->endpoint();
  if( endpoint == nullptr )
    return makeError( QStringLiteral( "the session is over" ) );
  if( request.contains( QLatin1String( "participant" ) ) && !endpoint->isParticipant( uuidField( request, "participant" ) ) )
  {
    m_stats.notePluginBridgeCommandRefused();
    return makeError( QStringLiteral( "not a participant" ) );
  }
  return QJsonObject();
}

QJsonObject PluginBridgeServer::handleSend( const QJsonObject& request, PluginBridgeConnection* connection, bool to_one ) const
{
  PluginHostInterface* host = connection->endpoint()->host();
  const QString bytes_text = request.value( "bytes" ).toString();
  const auto decoded = QByteArray::fromBase64Encoding( bytes_text.toLatin1(), QByteArray::AbortOnBase64DecodingErrors );
  if( !request.value( "bytes" ).isString() || !decoded )
    return makeError( QStringLiteral( "bytes must be base64" ) );
  if( decoded.decoded.size() > maxDataBytes() )
    return makeError( QStringLiteral( "bytes over maxDataBytes (%1)" ).arg( maxDataBytes() ) );
  DeliveryClass delivery_class = DeliveryClass::Durable;
  if( !PluginBridgeWords::deliveryClassFromWord( request.value( "deliveryClass" ).toString(), &delivery_class ) )
    return makeError( QStringLiteral( "deliveryClass must be durable, fresh or bounded" ) );
  const qint64 deadline_msecs = request.value( "deadlineMsecs" ).toInteger( 0 );
  if( delivery_class == DeliveryClass::Bounded && ( deadline_msecs <= 0 || deadline_msecs > std::numeric_limits<quint32>::max() ) )
    return makeError( QStringLiteral( "a bounded send needs deadlineMsecs above 0" ) );
  SendPriority priority = SendPriority::Chat;
  if( request.contains( QLatin1String( "priority" ) ) && !PluginBridgeWords::priorityFromWord( request.value( "priority" ).toString(), &priority ) )
    return makeError( QStringLiteral( "priority must be control, chat, media or bulk" ) );

  // A game for one has nobody else at the table: said plainly, so the page can tell it from a session that ended.
  const QList<PluginParticipant> participants = host->participants();
  if( std::ranges::none_of( participants, [ host ]( const PluginParticipant& participant ) { return participant.userId != host->localUserId(); } ) )
    return makeError( QStringLiteral( "nobody to send to: you are alone in this session" ) );

  const quint32 deadline = delivery_class == DeliveryClass::Bounded ? static_cast<quint32>( deadline_msecs ) : 0;
  const quint32 sequence = to_one ? host->sendTo( uuidField( request, "participant" ), decoded.decoded, delivery_class, deadline, priority )
                                  : host->send( decoded.decoded, delivery_class, deadline, priority );
  if( sequence == 0 )
    return makeError( QStringLiteral( "not sent: the session is not running" ) );
  return makeOk( QJsonObject{ { "sequence", static_cast<qint64>( sequence ) } } );
}

QJsonObject PluginBridgeServer::handleShareImage( const QJsonObject& request, PluginBridgeConnection* connection ) const
{
  const auto decoded = QByteArray::fromBase64Encoding( request.value( "bytes" ).toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors );
  if( !request.value( "bytes" ).isString() || !decoded )
    return makeError( QStringLiteral( "bytes must be base64" ) );
  if( !request.value( "more" ).isBool() )
    return makeError( QStringLiteral( "more must be true or false" ) );
  const SharedImageRefusal refusal = connection->endpoint()->takeImagePiece( decoded.decoded, request.value( "more" ).toBool() );
  if( refusal == SharedImageRefusal::None )
    return makeOk();
  QJsonObject reply = makeError( PluginBridgeWords::imageRefusalText( refusal ) );
  reply.insert( "code", PluginBridgeWords::imageRefusalWord( refusal ) );
  return reply;
}

void PluginBridgeServer::registerCommands()
{
  m_commands.setGuard( [ this ]( const QString& name, const QJsonObject& request, PluginBridgeConnection* connection ) { return guard( name, request, connection ); } );

  const CommandArgument session_argument{ "sessionId", "The session this connection serves -- the only one it may name.", true };
  const QList<CommandArgument> send_arguments{
    session_argument,
    { "bytes", "The plugin's own bytes, base64.", true },
    { "deliveryClass", "durable, fresh or bounded.", true },
    { "deadlineMsecs", "For bounded: how long from now the bytes are worth delivering.", false },
    { "priority", "control, chat (default), media or bulk.", false } };

  m_commands.registerCommand( QStringLiteral( "sessionId" ), QStringLiteral( "The session's id." ), { session_argument },
    []( const QJsonObject&, PluginBridgeConnection* connection )
    {
      return makeOk( QJsonObject{ { "sessionId", connection->sessionId().toString( QUuid::WithoutBraces ) } } );
    } );
  m_commands.registerCommand( QStringLiteral( "localUserId" ), QStringLiteral( "The local user's id: which participant this app plays." ), { session_argument },
    []( const QJsonObject&, PluginBridgeConnection* connection )
    {
      return makeOk( QJsonObject{ { "localUserId", connection->endpoint()->host()->localUserId().toString( QUuid::WithoutBraces ) } } );
    } );
  m_commands.registerCommand( QStringLiteral( "participants" ), QStringLiteral( "The session's participants, the local user included." ), { session_argument },
    []( const QJsonObject&, PluginBridgeConnection* connection )
    {
      return makeOk( QJsonObject{ { "participants", PluginBridgeWords::participantsToJson( connection->endpoint()->host()->participants() ) } } );
    } );
  m_commands.registerCommand( QStringLiteral( "send" ), QStringLiteral( "Sends bytes to every other participant; replies with their sequence." ), send_arguments,
    [ this ]( const QJsonObject& request, PluginBridgeConnection* connection ) { return handleSend( request, connection, false ); } );
  QList<CommandArgument> send_to_arguments = send_arguments;
  send_to_arguments.insert( 1, CommandArgument{ "participant", "The one participant to send to.", true } );
  m_commands.registerCommand( QStringLiteral( "sendTo" ), QStringLiteral( "Sends bytes to one participant (a dealt hand); replies with their sequence." ), send_to_arguments,
    [ this ]( const QJsonObject& request, PluginBridgeConnection* connection ) { return handleSend( request, connection, true ); } );
  m_commands.registerCommand( QStringLiteral( "pathTo" ), QStringLiteral( "How a participant is reached now." ),
    { session_argument, { "participant", "The participant.", true } },
    []( const QJsonObject& request, PluginBridgeConnection* connection )
    {
      return makeOk( QJsonObject{ { "path", PluginBridgeWords::pathToJson( connection->endpoint()->host()->pathTo( uuidField( request, "participant" ) ) ) } } );
    } );
  m_commands.registerCommand( QStringLiteral( "notify" ), QStringLiteral( "Asks BeeBEEP to notify the user." ),
    { session_argument, { "title", "The notification's title.", true }, { "text", "Its text.", true } },
    []( const QJsonObject& request, PluginBridgeConnection* connection )
    {
      connection->endpoint()->host()->notify( request.value( "title" ).toString(), request.value( "text" ).toString() );
      return makeOk();
    } );
  // Its outcome is an event, `imageAnswered`: the person may take minutes, and replies come in request order.
  m_commands.registerCommand( QStringLiteral( "shareImage" ), QStringLiteral( "Hands the person a PNG or JPEG image, in pieces, to send into a chat; `imageAnswered` follows the last piece." ),
    { session_argument, { "bytes", "The next piece of the image, base64.", true }, { "more", "Another piece follows.", true } },
    [ this ]( const QJsonObject& request, PluginBridgeConnection* connection ) { return handleShareImage( request, connection ); } );
  // suspend and end are answered first, then acted on: the reply precedes the `suspended`/`ended` event and the end of file.
  m_commands.registerCommand( QStringLiteral( "suspend" ), QStringLiteral( "Puts a persistent session aside on this side; `suspended` and the end of file follow." ), { session_argument },
    []( const QJsonObject&, PluginBridgeConnection* connection )
    {
      BridgeSessionEndpoint* endpoint = connection->endpoint();
      if( !endpoint->isPersistent() )
        return makeError( QStringLiteral( "a live session cannot be suspended: end it" ) );
      QMetaObject::invokeMethod( endpoint, [ endpoint ]() { endpoint->host()->suspend(); }, Qt::QueuedConnection );
      return makeOk();
    } );
  m_commands.registerCommand( QStringLiteral( "end" ), QStringLiteral( "Ends the session for everybody; `ended` and the end of file follow." ),
    { session_argument, { "reason", "ended (default) or error.", false } },
    []( const QJsonObject& request, PluginBridgeConnection* connection )
    {
      PluginSessionControlPayload::Reason reason = PluginSessionControlPayload::Reason::Ended;
      // A running session ends normally or by a failure: the invite phase's reasons (declined, busy, expired...) are not the app's to give.
      if( request.contains( QLatin1String( "reason" ) )
          && ( !PluginBridgeWords::reasonFromWord( request.value( "reason" ).toString(), &reason )
               || ( reason != PluginSessionControlPayload::Reason::Ended && reason != PluginSessionControlPayload::Reason::Error ) ) )
        return makeError( QStringLiteral( "reason must be ended or error" ) );
      BridgeSessionEndpoint* endpoint = connection->endpoint();
      QMetaObject::invokeMethod( endpoint, [ endpoint, reason ]() { endpoint->host()->end( reason ); }, Qt::QueuedConnection );
      return makeOk();
    } );
  m_commands.registerCommand( QStringLiteral( "help" ), QStringLiteral( "Describes every command, or the one named." ),
    { session_argument, { "command", "One command to describe.", false } },
    [ this ]( const QJsonObject& request, PluginBridgeConnection* )
    {
      return request.contains( QLatin1String( "command" ) ) ? makeOk( m_commands.describe( request.value( "command" ).toString() ) ) : makeOk( m_commands.describeAll() );
    } );
}
