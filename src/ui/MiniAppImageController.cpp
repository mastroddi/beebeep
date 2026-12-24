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

#include "MiniAppImageController.h"
#include "CoreClient.h"
#include "Log.h"
#include "PluginBridgeWords.h"
#include "ScreenshotTaker.h"
#include "SharedImage.h"

#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrent>

#include <utility>

MiniAppImageController::MiniAppImageController( CoreClient& client, ScreenshotTaker& taker, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_taker( taker )
{
  setObjectName( QStringLiteral( "MiniAppImageController" ) );
  connect( &m_client, &CoreClient::stateReplaced, this, &MiniAppImageController::readOffers );
  // Queued: held() has then reached the conversation, which may have let the picture go (its strip full).
  connect( &m_taker, &ScreenshotTaker::heldChanged, this, &MiniAppImageController::readHeld, Qt::QueuedConnection );
}

void MiniAppImageController::readOffers()
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QHash<QUuid, int> offered;
  for( const PluginSession& session : plugins.sessions() )
  {
    const int number = plugins.sessionState( session.sessionId ).value( QStringLiteral( "imageOffer" ) ).toInt();
    if( number > 0 )
      offered.insert( session.sessionId, number );
  }

  QList<QUuid> withdrawn;
  for( auto it = m_offers.begin(); it != m_offers.end(); )
  {
    if( offered.value( it.key() ) == it->number )
    {
      ++it;
      continue;
    }
    if( !it->answered )
      withdrawn.append( it.key() );
    it = m_offers.erase( it );
  }
  for( const QUuid& session_id : std::as_const( withdrawn ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "lets the image of session" << session_id.toString( QUuid::WithoutBraces ) << "go: its page is gone";
    emit imageWithdrawn( session_id.toString( QUuid::WithoutBraces ) );
  }
  for( auto it = offered.cbegin(); it != offered.cend(); ++it )
  {
    if( m_offers.contains( it.key() ) )
      continue;
    m_offers.insert( it.key(), Offer{ it.value(), QImage(), QString(), false } );
    takeBytes( it.key(), it.value() );
  }
}

void MiniAppImageController::takeBytes( const QUuid& session_id, int number )
{
  m_client.askInvokeSession( session_id, QStringLiteral( "takeOfferedImage" ), { number }, this, [ this, session_id, number ]( const PluginInvokeResult& result )
  {
    if( !findOffer( session_id, number ) )
      return;
    const QByteArray bytes = result.value.toByteArray();
    if( result.ok && !bytes.isEmpty() )
      judge( session_id, number, bytes );
    else
      answer( session_id, false );
  } );
}

void MiniAppImageController::judge( const QUuid& session_id, int number, const QByteArray& bytes )
{
  auto* watcher = new QFutureWatcher<SharedImage>( this );
  connect( watcher, &QFutureWatcherBase::finished, this, [ this, watcher, session_id, number, size = bytes.size() ]()
  {
    const SharedImage shared = watcher->result();
    watcher->deleteLater();
    Offer* offer = findOffer( session_id, number );
    if( !offer )
      return; // its page went meanwhile
    if( shared.refusal() != SharedImageRefusal::None )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses the image of session" << session_id.toString( QUuid::WithoutBraces ) << "--" << PluginBridgeWords::imageRefusalWord( shared.refusal() );
      answer( session_id, false, PluginBridgeWords::imageRefusalWord( shared.refusal() ) );
      return;
    }
    offer->picture = shared.picture();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "has an image of session" << session_id.toString( QUuid::WithoutBraces ) << offer->picture.size() << "from" << size << "bytes";
    emit imageReady( session_id.toString( QUuid::WithoutBraces ) );
  } );
  watcher->setFuture( QtConcurrent::run( &SharedImage::fromBytes, bytes ) );
}

bool MiniAppImageController::isWaiting( const QString& session_id ) const
{
  const auto it = m_offers.constFind( QUuid::fromString( session_id ) );
  return it != m_offers.cend() && !it->answered && !it->picture.isNull();
}

void MiniAppImageController::putInChat( const QString& session_id, QObject* conversation )
{
  if( !isWaiting( session_id ) )
    return;
  const QUuid id = QUuid::fromString( session_id );
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QString plugin_id;
  for( const PluginSession& session : plugins.sessions() )
  {
    if( session.sessionId == id )
      plugin_id = session.pluginId;
  }
  const std::optional<PluginManifest> manifest = plugins.findManifest( plugin_id );
  Offer& offer = m_offers[ id ];
  const QImage picture = std::exchange( offer.picture, QImage() );
  const QString token = m_taker.holdFromMiniApp( picture, manifest ? manifest->name : plugin_id, conversation );
  if( token.isEmpty() )
    answer( id, false ); // said at the conversation's "+" already
  else
    offer.heldToken = token;
}

void MiniAppImageController::decline( const QString& session_id )
{
  if( isWaiting( session_id ) )
    answer( QUuid::fromString( session_id ), false );
}

void MiniAppImageController::readHeld()
{
  QHash<QUuid, bool> ended;
  for( auto it = m_offers.cbegin(); it != m_offers.cend(); ++it )
  {
    if( !it->answered && !it->heldToken.isEmpty() && !m_taker.isEncoding( it->heldToken ) )
      ended.insert( it.key(), !m_taker.heldName( it->heldToken ).isEmpty() );
  }
  for( auto it = ended.cbegin(); it != ended.cend(); ++it )
    answer( it.key(), it.value() );
}

void MiniAppImageController::answer( const QUuid& session_id, bool taken, const QString& refusal )
{
  const auto it = m_offers.find( session_id );
  if( it == m_offers.end() || it->answered )
    return;
  // Kept, answered, until the session publishes the offer gone: the number still published is not a new image.
  it->answered = true;
  it->picture = QImage();
  m_client.askInvokeSession( session_id, QStringLiteral( "answerOfferedImage" ), { it->number, taken, refusal }, this, []( const PluginInvokeResult& ) {} );
}

MiniAppImageController::Offer* MiniAppImageController::findOffer( const QUuid& session_id, int number )
{
  const auto it = m_offers.find( session_id );
  return it != m_offers.end() && it->number == number && !it->answered ? &it.value() : nullptr;
}
