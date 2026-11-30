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


#include "ScreenSharingBar.h"
#include "CoreClient.h"
#include "Log.h"
#include "PluginSession.h"

#include <QLocale>

ScreenSharingBar::ScreenSharingBar( CoreClient& client, QObject* parent )
  : QObject( parent )
  , m_client( client )
{
  setObjectName( QStringLiteral( "ScreenSharingBar" ) );
  connect( &m_client, &CoreClient::sessionStarted, this, &ScreenSharingBar::onSessionStarted );
  connect( &m_client, &CoreClient::sessionEnded, this, &ScreenSharingBar::onSessionEnded );
  connect( &m_client, &CoreClient::sessionOptionChanged, this, [ this ]( const QUuid& session_id ) { if( session_id == m_sessionId ) emit shareChanged(); } );
  // A viewer's name changed meanwhile: the bar follows.
  connect( &m_client, &CoreClient::userUpdated, this, [ this ]() { if( !m_sessionId.isNull() ) emit shareChanged(); } );
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]() { if( !m_sessionId.isNull() ) emit shareChanged(); } );
}

void ScreenSharingBar::onSessionStarted( const PluginSession& session )
{
  if( !m_sessionId.isNull() || !m_client.state().plugins().isCapturingScreen( session.sessionId ) )
    return;
  m_sessionId = session.sessionId;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows the share of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
  emit shareChanged();
}

void ScreenSharingBar::onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
{
  Q_UNUSED( reason )
  if( session_id != m_sessionId )
    return;
  m_sessionId = QUuid();
  emit shareChanged();
}

QStringList ScreenSharingBar::viewerNames() const
{
  const CoreState& state = m_client.state();
  QStringList names;
  for( const QUuid& participant : state.plugins().session( m_sessionId ).participants )
  {
    if( participant == state.users().localUser().privateUuid() )
      continue;
    const User user = state.users().findUserByUuid( participant );
    //: The sharing bar when a viewer is not known here (yet).
    names.append( user.isValid() && !user.profile().displayName().isEmpty() ? user.profile().displayName() : tr( "Unknown" ) );
  }
  return names;
}

QVariantMap ScreenSharingBar::share() const
{
  if( m_sessionId.isNull() )
    return {};
  return {
    { QStringLiteral( "sessionId" ), m_sessionId.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "names" ), viewerNames() },
    { QStringLiteral( "text" ), text() },
    { QStringLiteral( "options" ), options() },
  };
}

QVariantList ScreenSharingBar::options() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QVariantList list;
  for( const PluginSessionOption& option : plugins.sessionOptions( m_sessionId ) )
  {
    list.append( QVariantMap{
      { QStringLiteral( "id" ), option.id },
      { QStringLiteral( "name" ), option.name },
      { QStringLiteral( "description" ), option.description },
      { QStringLiteral( "on" ), plugins.isSessionOptionOn( m_sessionId, option.id ) },
    } );
  }
  return list;
}

QString ScreenSharingBar::text() const
{
  if( m_sessionId.isNull() )
    return QString();
  //: The bar on top of every page while the screen is shared; %1 who sees it ("Laura", "Laura and Luca").
  const QString sentence = tr( "You are sharing your screen with %1" ).arg( QLocale().createSeparatedList( viewerNames() ) );
  const QStringList states = stateWords();
  if( states.isEmpty() )
    return sentence;
  //: The sharing bar's sentence while an option that names a state is on: %1 the sentence, %2 the state ("paused").
  return tr( "%1 (%2)" ).arg( sentence, states.join( QStringLiteral( ", " ) ) );
}

QStringList ScreenSharingBar::stateWords() const
{
  const CoreStatePlugins& plugins = m_client.state().plugins();
  QStringList words;
  for( const PluginSessionOption& option : plugins.sessionOptions( m_sessionId ) )
  {
    if( !option.stateWord.isEmpty() && plugins.isSessionOptionOn( m_sessionId, option.id ) )
      words.append( option.stateWord );
  }
  return words;
}

void ScreenSharingBar::stop()
{
  if( m_sessionId.isNull() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "stops the share of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
  m_client.endSession( m_sessionId );
}

void ScreenSharingBar::setOption( const QString& option_id, bool on )
{
  if( m_sessionId.isNull() )
    return;
  m_client.setSessionOption( m_sessionId, option_id, on ); // its sessionOptionChanged() repaints
}
