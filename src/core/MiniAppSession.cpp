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



#include "MiniAppSession.h"
#include "Log.h"
#include "MiniAppBrowserRoute.h"
#include "MiniAppServer.h"
#include "PluginBridgeServer.h"
#include "PluginBridgeToken.h"
#include "PluginBridgeWords.h"
#include "PluginHostInterface.h"

#include <utility>

MiniAppSession::MiniAppSession( const QUuid& session_id, const QString& plugin_id, const QString& plugin_name, const PluginMode& mode, PluginHostInterface* host,
                                PluginBridgeServer& server, MiniAppServer& mini_app_server, BundleSource bundle_source, QObject* parent )
 : BridgeSessionEndpoint( session_id, plugin_id, plugin_name, mode, host, server, parent ),
   m_miniAppServer( mini_app_server ),
   m_bundleSource( std::move( bundle_source ) )
{
  setObjectName( QStringLiteral( "MiniAppSession" ) );
}

MiniAppSession::~MiniAppSession()
{
  if( m_served )
    m_miniAppServer.closeSession( sessionId() );
  PluginBridgeToken::wipe( m_resumeDigest );
}

void MiniAppSession::open()
{
  QString error;
  const MiniAppBundle bundle = m_bundleSource ? m_bundleSource( &error ) : MiniAppBundle();
  if( !bundle.isValid() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot open" << pluginId() << "--" << error;
    appUnavailable( true );
    return;
  }
  if( m_miniAppServer.openSession( sessionId(), pluginId(), bundle ).isEmpty() )
  {
    appUnavailable( true );
    return;
  }
  m_served = true;
  // Awaited from now on, with no token out yet: whoever opens the page (the browser, a web view, the console) asks relaunch()
  // for a URL and a token; nobody within bridgeTokenSecs, and the page never came.
  awaitApp( server().config().bridgeTokenSecs * 1000 );
  // The port and never the URL: its path holds the secret that opens the page.
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "serving" << pluginId() << "for session" << qPrintable( sessionId().toString( QUuid::WithoutBraces ) )
                        << "on port" << m_miniAppServer.pageUrl( sessionId() ).port();
  // Last: a screen asks for its launch the moment it hears this, and awaitApp() above withdraws any launch made before it.
  emit readyChanged();
}

QUrl MiniAppSession::relaunch()
{
  if( !m_served || appState() == AppState::Gone || appState() == AppState::Over )
    return QUrl();
  dropImage();
  if( appState() == AppState::Attached )
    detach( c_closeReplacedReason );
  m_awaitingResume = false;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "a new launch of session" << qPrintable( sessionId().toString( QUuid::WithoutBraces ) );
  PluginBridgeToken::wipe( m_resumeDigest );
  m_resumeDigest.clear();
  QByteArray token = expectToken( server().config().bridgeTokenSecs * 1000 );
  QUrl url = m_miniAppServer.pageUrl( sessionId() );
  // The fragment: never sent to the server, read once by beebeep.js and removed from the address bar.
  url.setFragment( QStringLiteral( "session=%1&token=%2" ).arg( sessionId().toString( QUuid::WithoutBraces ), QString::fromLatin1( token ) ) );
  PluginBridgeToken::wipe( token );
  return url;
}

QUrl MiniAppSession::newLaunchUrl()
{
  return relaunch();
}

bool MiniAppSession::openInBrowser()
{
  MiniAppBrowserRoute* route = m_miniAppServer.browserRoute();
  if( route == nullptr || !route->isAvailable() )
    return false;
  const QUrl url = relaunch();
  connect( route, &MiniAppBrowserRoute::openRefused, this, &MiniAppSession::onBrowserOpenRefused, Qt::UniqueConnection );
  return !url.isEmpty() && route->open( sessionId(), url );
}

void MiniAppSession::onBrowserOpenRefused( const QUuid& session_id )
{
  if( session_id != sessionId() )
    return;
  ++m_browserRefusals;
  emit browserOpenRefused();
}

SharedImageRefusal MiniAppSession::takeImagePiece( const QByteArray& bytes, bool more )
{
  if( m_imageOffer != 0 )
    return SharedImageRefusal::Busy;
  if( m_imageBytes.size() + bytes.size() > c_maxImageBytes )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refuses an image of" << pluginId() << "over" << c_maxImageBytes << "bytes";
    m_imageBytes.clear();
    return SharedImageRefusal::TooLarge;
  }
  m_imageBytes.append( bytes );
  if( more )
    return SharedImageRefusal::None;
  if( m_imageBytes.isEmpty() )
    return SharedImageRefusal::NotSupported;
  m_imageOffer = ++m_imageOffersMade;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "offers image" << m_imageOffer << "of" << pluginId() << "to the person," << m_imageBytes.size() << "bytes";
  emit imageOfferChanged();
  // Nobody to show it to: said at once, never left waiting -- after this call, whose reply goes first.
  if( !host()->makesGuiParts() )
    QMetaObject::invokeMethod( this, [ this, offer = m_imageOffer ]() { answerOfferedImage( offer, false, QString() ); }, Qt::QueuedConnection );
  return SharedImageRefusal::None;
}

QByteArray MiniAppSession::takeOfferedImage( int offer )
{
  if( offer == 0 || offer != m_imageOffer )
    return QByteArray();
  return std::exchange( m_imageBytes, QByteArray() );
}

void MiniAppSession::answerOfferedImage( int offer, bool taken, const QString& refusal )
{
  if( offer == 0 || offer != m_imageOffer )
    return; // its page is gone, or it was answered already
  dropImage();
  const SharedImageRefusal why = PluginBridgeWords::imageRefusalFromWord( refusal );
  QJsonObject answer{ { "taken", taken && why == SharedImageRefusal::None } };
  if( why != SharedImageRefusal::None )
  {
    answer.insert( "code", PluginBridgeWords::imageRefusalWord( why ) );
    answer.insert( "error", PluginBridgeWords::imageRefusalText( why ) );
  }
  sendEvent( QStringLiteral( "imageAnswered" ), answer );
}

void MiniAppSession::dropImage()
{
  m_imageBytes.clear();
  if( m_imageOffer == 0 )
    return;
  m_imageOffer = 0;
  emit imageOfferChanged();
}

QJsonObject MiniAppSession::authenticated()
{
  dropImage(); // a page starts with no image of the one before it
  QJsonObject facts = sessionFacts();
  // BeeBEEP's own language and colour scheme: the page follows them, not the browser's.
  const QJsonObject appearance = m_miniAppServer.appearance().toJson();
  for( auto it = appearance.constBegin(); it != appearance.constEnd(); ++it )
    facts.insert( it.key(), it.value() );
  // The launch file, if the page came by it, held a token that is spent now.
  if( MiniAppBrowserRoute* route = m_miniAppServer.browserRoute() )
    route->done( sessionId() );
  if( m_awaitingResume )
    server().countMiniAppResume();
  m_awaitingResume = false;
  m_everAttached = true;
  const int reconnect_secs = server().config().miniAppReconnectSecs;
  if( reconnect_secs > 0 )
  {
    // The next token, for this page alone to come back with: its digest kept here, handed to the bridge only once the page is gone.
    QByteArray token = PluginBridgeToken::mint( server().tokenSource() );
    PluginBridgeToken::wipe( m_resumeDigest );
    m_resumeDigest = PluginBridgeToken::digest( token );
    facts.insert( "resumeToken", QString::fromLatin1( token ) );
    PluginBridgeToken::wipe( token );
  }
  facts.insert( "reconnectSecs", reconnect_secs );
  return facts;
}

void MiniAppSession::onAppGone()
{
  dropImage();
  const int reconnect_secs = server().config().miniAppReconnectSecs;
  if( reconnect_secs <= 0 || m_resumeDigest.isEmpty() )
  {
    appUnavailable( false );
    return;
  }
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "waiting" << reconnect_secs << "s for the page of session" << qPrintable( sessionId().toString( QUuid::WithoutBraces ) )
                        << "to come back";
  host()->setDataHeld( true );
  m_awaitingResume = true;
  expectDigest( m_resumeDigest, reconnect_secs * 1000 );
  PluginBridgeToken::wipe( m_resumeDigest );
  m_resumeDigest.clear();
}

void MiniAppSession::onSuspended()
{
  dropImage();
  BridgeSessionEndpoint::onSuspended();
  if( MiniAppBrowserRoute* route = m_miniAppServer.browserRoute() )
    route->done( sessionId() );
  if( m_served )
  {
    m_miniAppServer.closeSession( sessionId() );
    m_served = false;
    emit readyChanged();
  }
}

void MiniAppSession::onEnded( PluginSessionControlPayload::Reason reason )
{
  dropImage();
  BridgeSessionEndpoint::onEnded( reason );
  if( MiniAppBrowserRoute* route = m_miniAppServer.browserRoute() )
    route->done( sessionId() );
  if( m_served )
  {
    m_miniAppServer.closeSession( sessionId() );
    m_served = false;
    emit readyChanged();
  }
}

QObject* MiniAppSession::stateObject()
{
  return this;
}

QString MiniAppSession::unavailableText( bool never_came ) const
{
  const QString name = pluginName();
  if( never_came && !m_everAttached )
    return mode().persistent ? tr( "%1 could not be opened. The session is paused: resume it to try again." ).arg( name )
                             : tr( "%1 could not be opened. The session ends for everyone." ).arg( name );
  return mode().persistent ? tr( "%1 closed: its page was closed. The session is paused: resume it to go on." ).arg( name )
                           : tr( "%1's page was closed: the session ends for everyone." ).arg( name );
}
