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



#include "MiniAppServer.h"
#include "Log.h"
#include "NetworkStats.h"
#include "PluginBridgeServer.h"
#include "PluginBridgeToken.h"
#include "PluginBridgeWebSocketConnection.h"

#include <QFile>
#include <QHttpHeaders>
#include <QHttpServerConfiguration>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QHttpServerWebSocketUpgradeResponse>
#include <QTcpServer>
#include <QWebSocket>

namespace
{

constexpr int c_capabilityBytes = 16;
constexpr auto c_sessionPrefix = "/s/";
/** Where a browser asks for a page's icon by itself, at the origin's root, when the page names none. */
constexpr auto c_faviconPath = "/favicon.ico";
constexpr auto c_sdkResource = ":/miniapp/beebeep.js";
/**
 * The longest request target Qt's parser lets through, in bytes as sent: past it Qt answers 414 before the server sees a byte.
 * The longest legal one is under 2.3 KB -- `/s/`, 32 hex, `/`, and a bundle path of at most 255 characters, nine bytes each when
 * percent-encoded UTF-8. **Deliberately a constant, not a parameter**: a bound on what is decoded, not a network number to tune;
 * Qt's own 64 KiB let a single request hold the core thread tens of milliseconds in its parser.
 */
constexpr qint64 c_maxUrlBytes = 4096;

bool isCapability( QStringView text )
{
  if( text.size() != 2 * c_capabilityBytes )
    return false;
  return std::all_of( text.begin(), text.end(), []( QChar character )
  {
    return ( character >= QLatin1Char( '0' ) && character <= QLatin1Char( '9' ) ) || ( character >= QLatin1Char( 'a' ) && character <= QLatin1Char( 'f' ) );
  } );
}

QByteArray originOf( quint16 port )
{
  return QByteArrayLiteral( "http://127.0.0.1:" ) + QByteArray::number( port );
}

// What every response carries, whatever it is: nothing sniffed, nothing cached, nothing referred, nothing framed.
QHttpHeaders baseHeaders( quint16 port )
{
  QHttpHeaders headers;
  headers.append( QByteArrayLiteral( "Content-Security-Policy" ), MiniAppServer::contentSecurityPolicy( port ) );
  headers.append( QByteArrayLiteral( "X-Content-Type-Options" ), QByteArrayLiteral( "nosniff" ) );
  headers.append( QHttpHeaders::WellKnownHeader::CacheControl, QByteArrayLiteral( "no-store" ) );
  headers.append( QByteArrayLiteral( "Referrer-Policy" ), QByteArrayLiteral( "no-referrer" ) );
  headers.append( QByteArrayLiteral( "Cross-Origin-Opener-Policy" ), QByteArrayLiteral( "same-origin" ) );
  headers.append( QByteArrayLiteral( "Cross-Origin-Resource-Policy" ), QByteArrayLiteral( "same-origin" ) );
  headers.append( QByteArrayLiteral( "Permissions-Policy" ),
                  QByteArrayLiteral( "camera=(), microphone=(), geolocation=(), usb=(), serial=(), payment=(), display-capture=()" ) );
  return headers;
}

} // anonymous namespace

const QString MiniAppServer::c_bridgePath = QStringLiteral( "bridge" );

MiniAppServer::MiniAppServer( NetworkStats& stats, PluginBridgeServer& bridge, QObject* parent )
 : QAbstractHttpServer( parent ),
   m_stats( stats ),
   m_bridge( bridge )
{
  setObjectName( QStringLiteral( "MiniAppServer" ) );
  // No route takes a body (GET only, the WebSocket upgrade a GET too): Qt answers 413 to one before reading it.
  QHttpServerConfiguration configuration = this->configuration();
  configuration.setMaximumUrlSize( c_maxUrlBytes );
  configuration.setMaximumBodySize( 0 );
  setConfiguration( configuration );
  QFile sdk{ QString::fromLatin1( c_sdkResource ) };
  if( sdk.open( QIODevice::ReadOnly ) )
    m_sdkScript = sdk.readAll();
  else
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot read" << c_sdkResource << "-- a page will find no beebeep.js";
  addWebSocketUpgradeVerifier( this, [ this ]( const QHttpServerRequest& request ) { return verifyUpgrade( request ); } );
  connect( this, &QAbstractHttpServer::newWebSocketConnection, this, &MiniAppServer::onNewWebSocket );
}

MiniAppServer::~MiniAppServer()
{
  for( const QPointer<QWebSocket>& socket : std::as_const( m_upgraded ) )
  {
    if( socket )
      PluginBridgeWebSocketConnection::cutOff( *socket );
  }
}

void MiniAppServer::setPortMemory( PortRecall recall, PortRemember remember )
{
  m_portRecall = std::move( recall );
  m_portRemember = std::move( remember );
}

QByteArray MiniAppServer::contentSecurityPolicy( quint16 port )
{
  // The bundle's own files and BeeBEEP's WebSocket, nothing else: no fetch, image, font or socket off the page, no eval, no
  // inline script, no frame around it, no form posting anywhere. `sandbox` without allow-popups or allow-forms: no window.open(),
  // no form; allow-same-origin keeps its storage and the WebSocket's Origin. **What it does not stop**, measured in Chrome: a
  // top-level page navigating itself away (location = ...) -- CSP has no navigate-to; the page leaving closes its socket and the
  // session follows the page gone.
  return QByteArrayLiteral( "default-src 'self'; img-src 'self' data: blob:; style-src 'self'; connect-src ws://127.0.0.1:" ) + QByteArray::number( port )
         + QByteArrayLiteral( "; frame-ancestors 'none'; base-uri 'none'; form-action 'none'; object-src 'none'; sandbox allow-scripts allow-same-origin" );
}

QTcpServer* MiniAppServer::bindBundlePort( const QString& bundle_id )
{
  const quint16 remembered = m_portRecall ? m_portRecall( bundle_id ) : quint16( 0 );
  const quint16 wanted = remembered != 0 ? remembered : static_cast<quint16>( m_bridge.config().miniAppPort );
  // **Deliberately never deleted once bound**: an upgraded page's socket came from this
  // server, and may still be flushing its last event when the session goes -- closing stops the listening, the object stays
  // (with QAbstractHttpServer's own hook on it) and listens again for the bundle's next session.
  QTcpServer* tcp_server = m_ports.value( bundle_id );
  const bool fresh = tcp_server == nullptr;
  if( fresh )
    tcp_server = new QTcpServer( this );
  // The wanted port when free, else an ephemeral one -- remembered in its place, so the bundle keeps that origin from now on.
  if( ( wanted == 0 || !tcp_server->listen( QHostAddress::LocalHost, wanted ) ) && !tcp_server->listen( QHostAddress::LocalHost, 0 ) )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot listen on 127.0.0.1 for" << bundle_id << "--" << tcp_server->errorString();
    if( fresh )
      delete tcp_server;
    return nullptr;
  }
  if( fresh )
  {
    if( !bind( tcp_server ) )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot serve" << bundle_id << "on port" << tcp_server->serverPort();
      delete tcp_server;
      return nullptr;
    }
    m_ports.insert( bundle_id, tcp_server );
  }
  if( tcp_server->serverPort() != remembered && m_portRemember )
    m_portRemember( bundle_id, tcp_server->serverPort() );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "serving" << bundle_id << "on 127.0.0.1 port" << tcp_server->serverPort();
  return tcp_server;
}

QString MiniAppServer::mintCapability() const
{
  // The bridge's own source of secrets (injectable, as the tokens'), c_capabilityBytes of it as lowercase hex.
  QByteArray bytes( c_capabilityBytes, '\0' );
  m_bridge.tokenSource()( reinterpret_cast<quint8*>( bytes.data() ), static_cast<int>( bytes.size() ) );
  return QString::fromLatin1( bytes.toHex() );
}

QUrl MiniAppServer::openSession( const QUuid& session_id, const QString& bundle_id, const MiniAppBundle& bundle )
{
  if( !bundle.isValid() )
    return QUrl();
  closeSession( session_id );
  QTcpServer* tcp_server = m_ports.value( bundle_id );
  if( tcp_server == nullptr || !tcp_server->isListening() )
  {
    tcp_server = bindBundlePort( bundle_id );
    if( tcp_server == nullptr )
      return QUrl();
  }
  Served served{ bundle_id, mintCapability(), bundle, QUrl() };
  served.pageUrl = QUrl( QStringLiteral( "http://127.0.0.1:%1%2%3/%4" ).arg( tcp_server->serverPort() ).arg( QLatin1String( c_sessionPrefix ), served.capability, bundle.entry() ) );
  m_sessionByCapability.insert( served.capability, session_id );
  const QUrl url = served.pageUrl;
  m_sessions.insert( session_id, std::move( served ) );
  return url;
}

void MiniAppServer::closeSession( const QUuid& session_id )
{
  const auto it = m_sessions.constFind( session_id );
  if( it == m_sessions.constEnd() )
    return;
  const QString bundle_id = it->bundleId;
  m_sessionByCapability.remove( it->capability );
  m_sessions.erase( it );
  const bool still_served = std::any_of( m_sessions.cbegin(), m_sessions.cend(), [ &bundle_id ]( const Served& served ) { return served.bundleId == bundle_id; } );
  if( still_served )
    return;
  QTcpServer* tcp_server = m_ports.value( bundle_id );
  if( tcp_server != nullptr && tcp_server->isListening() )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "closing port" << tcp_server->serverPort() << "of" << bundle_id << "-- its last session is gone";
    tcp_server->close(); // not deleted: bindBundlePort()
  }
}

QUrl MiniAppServer::pageUrl( const QUuid& session_id ) const
{
  const auto it = m_sessions.constFind( session_id );
  return it == m_sessions.constEnd() ? QUrl() : it->pageUrl;
}

quint16 MiniAppServer::portOf( const QString& bundle_id ) const
{
  const QTcpServer* tcp_server = m_ports.value( bundle_id );
  return tcp_server == nullptr || !tcp_server->isListening() ? quint16( 0 ) : tcp_server->serverPort();
}

const MiniAppServer::Served* MiniAppServer::sessionOf( const QHttpServerRequest& request, QString* rest, bool* host_ok ) const
{
  const quint16 port = request.localPort();
  *host_ok = request.headers().value( QHttpHeaders::WellKnownHeader::Host ) == QByteArrayView( QByteArrayLiteral( "127.0.0.1:" ) + QByteArray::number( port ) );
  if( !*host_ok )
    return nullptr;
  const QString path = request.url().path( QUrl::FullyDecoded );
  if( !path.startsWith( QLatin1String( c_sessionPrefix ) ) )
    return nullptr;
  const qsizetype capability_start = qsizetype( qstrlen( c_sessionPrefix ) );
  const qsizetype slash = path.indexOf( QLatin1Char( '/' ), capability_start );
  if( slash < 0 )
    return nullptr;
  const QStringView capability = QStringView( path ).mid( capability_start, slash - capability_start );
  if( !isCapability( capability ) )
    return nullptr;
  const auto session = m_sessionByCapability.constFind( capability.toString() );
  if( session == m_sessionByCapability.constEnd() )
    return nullptr;
  const auto served = m_sessions.constFind( *session ); // never operator[]: on a const hash it returns a copy
  if( served == m_sessions.constEnd() )
    return nullptr;
  // A session is served on its own bundle's port only: another bundle's page, on another origin, finds nothing here.
  if( portOf( served->bundleId ) != port )
    return nullptr;
  *rest = path.mid( slash + 1 );
  return &served.value();
}

bool MiniAppServer::handleRequest( const QHttpServerRequest& request, QHttpServerResponder& responder )
{
  QString rest;
  bool host_ok = false;
  const Served* served = sessionOf( request, &rest, &host_ok );
  if( !host_ok )
  {
    refuse( responder, 421 );
    return true;
  }
  if( request.method() != QHttpServerRequest::Method::Get )
  {
    refuse( responder, 405 );
    return true;
  }
  const QByteArray* bytes = nullptr;
  QByteArray mime_type;
  if( request.url().path( QUrl::FullyDecoded ) == QLatin1String( c_faviconPath ) )
  {
    // Any session of the port's bundle: they all serve the same bundle's icon. A PNG under the .ico name is what browsers read.
    const Served* on_port = sessionOnPort( request.localPort() );
    if( on_port != nullptr && !on_port->bundle.iconPng().isEmpty() )
    {
      bytes = &on_port->bundle.iconPng();
      mime_type = QByteArrayLiteral( "image/png" );
    }
  }
  else if( served != nullptr && rest == MiniAppBundle::c_sdkFileName )
  {
    bytes = &m_sdkScript;
    mime_type = MiniAppBundle::mimeTypeFor( rest );
  }
  else if( served != nullptr )
  {
    bytes = served->bundle.file( rest );
    mime_type = MiniAppBundle::mimeTypeFor( rest );
  }
  if( bytes == nullptr )
  {
    refuse( responder, 404 );
    return true;
  }
  QHttpHeaders headers = baseHeaders( request.localPort() );
  headers.append( QHttpHeaders::WellKnownHeader::ContentType, mime_type );
  responder.write( *bytes, headers );
  m_stats.noteMiniAppPagesServed();
  return true;
}

const MiniAppServer::Served* MiniAppServer::sessionOnPort( quint16 port ) const
{
  for( auto it = m_sessions.constBegin(); it != m_sessions.constEnd(); ++it )
  {
    if( portOf( it->bundleId ) == port )
      return &it.value();
  }
  return nullptr;
}

void MiniAppServer::missingHandler( const QHttpServerRequest&, QHttpServerResponder& responder )
{
  refuse( responder, 404 );
}

void MiniAppServer::refuse( QHttpServerResponder& responder, int status )
{
  m_stats.noteMiniAppRequestsRefused();
  QHttpHeaders headers;
  headers.append( QByteArrayLiteral( "X-Content-Type-Options" ), QByteArrayLiteral( "nosniff" ) );
  headers.append( QHttpHeaders::WellKnownHeader::CacheControl, QByteArrayLiteral( "no-store" ) );
  responder.write( QByteArray(), headers, static_cast<QHttpServerResponder::StatusCode>( status ) );
}

QHttpServerWebSocketUpgradeResponse MiniAppServer::verifyUpgrade( const QHttpServerRequest& request )
{
  QString rest;
  bool host_ok = false;
  const Served* served = sessionOf( request, &rest, &host_ok );
  // The page's own origin only: a WebSocket opened by any other page -- a remote site, another bundle -- carries another Origin.
  const bool origin_ok = request.headers().value( QHttpHeaders::WellKnownHeader::Origin ) == QByteArrayView( originOf( request.localPort() ) );
  if( served == nullptr || rest != c_bridgePath || !origin_ok )
  {
    m_stats.noteMiniAppUpgradesRefused();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refusing a WebSocket upgrade --" << ( !host_ok ? "a foreign Host" : !origin_ok ? "a foreign Origin" : "an unknown path" );
    return QHttpServerWebSocketUpgradeResponse::deny( 403, QByteArrayLiteral( "Forbidden" ) );
  }
  return QHttpServerWebSocketUpgradeResponse::accept();
}

void MiniAppServer::onNewWebSocket()
{
  while( hasPendingWebSocketConnections() )
  {
    std::unique_ptr<QWebSocket> socket = nextPendingWebSocketConnection();
    if( !socket )
      continue;
    m_upgraded.removeIf( []( const QPointer<QWebSocket>& upgraded ) { return upgraded.isNull(); } );
    m_upgraded.append( socket.get() );
    m_bridge.acceptWebSocket( socket.release() ); // from here on the bridge's: the banner, auth, the guard
  }
}
