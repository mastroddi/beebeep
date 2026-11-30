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



#include "LiveSessionBar.h"
#include "DurationText.h"
#include "CoreClient.h"
#include "Log.h"

namespace
{
  /** The length shown is in seconds: once a second is enough. */
  constexpr int c_tickMsecs = 1000;
}

LiveSessionBar::LiveSessionBar( CoreClient& client, QObject* parent )
 : QObject( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "LiveSessionBar" ) );
  m_tickTimer.setInterval( c_tickMsecs );
  connect( &m_tickTimer, &QTimer::timeout, this, &LiveSessionBar::sessionChanged );
  connect( &m_client, &CoreClient::sessionStarted, this, &LiveSessionBar::onSessionStarted );
  connect( &m_client, &CoreClient::sessionEnded, this, &LiveSessionBar::onSessionEnded );
  connect( &m_client, &CoreClient::sessionMutedChanged, this, [ this ]( const QUuid& session_id ) { if( session_id == m_sessionId ) emit sessionChanged(); } );
  // The other side's name or picture changed meanwhile: the bar follows.
  connect( &m_client, &CoreClient::userUpdated, this, [ this ]() { if( !m_sessionId.isNull() ) emit sessionChanged(); } );
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]() { if( !m_sessionId.isNull() ) emit sessionChanged(); } );
}

LiveSessionBar::~LiveSessionBar() = default;

void LiveSessionBar::onSessionStarted( const PluginSession& session )
{
  const std::optional<PluginManifest> manifest = m_client.state().plugins().findManifest( session.pluginId );
  if( !manifest || !manifest->mode( session.modeId ).rings || !m_sessionId.isNull() )
    return; // two ringing plugins live at once (one live session per plugin): the first keeps the bar
  m_sessionId = session.sessionId;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
  m_tickTimer.start();
  emit sessionChanged();
}

void LiveSessionBar::onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
{
  Q_UNUSED( reason ) // over is over: the chat's badge says how
  if( session_id != m_sessionId )
    return;
  m_sessionId = QUuid();
  m_tickTimer.stop();
  emit sessionChanged();
}

QVariantMap LiveSessionBar::session() const
{
  return m_sessionId.isNull() ? QVariantMap() : describe( m_client.state(), m_sessionId );
}

QVariantMap LiveSessionBar::describe( const CoreState& state, const QUuid& session_id )
{
  const CoreStatePlugins& plugins = state.plugins();
  const PluginSession record = plugins.session( session_id );
  const std::optional<PluginManifest> manifest = plugins.findManifest( record.pluginId );
  if( !manifest )
    return {};
  const PluginMode mode = manifest->mode( record.modeId );
  User other;
  for( const QUuid& participant : record.participants )
  {
    if( participant != state.users().localUser().privateUuid() )
    {
      other = state.users().findUserByUuid( participant );
      break;
    }
  }
  const QString mode_name = mode.name.isEmpty() ? manifest->name : mode.name;
  //: The in-call bar when the other side is not known here (yet).
  const QString other_name = other.isValid() && !other.profile().displayName().isEmpty() ? other.profile().displayName() : tr( "Unknown" );
  const qint64 elapsed = plugins.sessionElapsedMsecs( session_id ); // the monotonic base the close takes: a clock corrected mid-call moves neither
  const QDateTime avatar_modified = other.avatar().lastModified();
  return {
    { QStringLiteral( "sessionId" ), session_id.toString( QUuid::WithoutBraces ) },
    { QStringLiteral( "pluginId" ), record.pluginId },
    { QStringLiteral( "modeId" ), record.modeId },
    { QStringLiteral( "modeName" ), mode_name },
    { QStringLiteral( "iconName" ), mode.iconName },
    { QStringLiteral( "otherId" ), QVariant::fromValue( other.id() ) },
    { QStringLiteral( "otherName" ), other_name },
    { QStringLiteral( "colorHex" ), other.profile().color() },
    { QStringLiteral( "avatarVersion" ), avatar_modified.isValid() ? avatar_modified.toMSecsSinceEpoch() : qint64( 0 ) },
    //: The in-call bar's second line, under the name: %1 is the mode ("Voice call").
    { QStringLiteral( "stateText" ), tr( "%1 in progress" ).arg( mode_name ) },
    //: The in-call bar as a screen reader says it: %1 the mode ("Voice call"), %2 the other side.
    { QStringLiteral( "text" ), tr( "%1 with %2" ).arg( mode_name, other_name ) },
    { QStringLiteral( "duration" ), elapsed >= 0 ? DurationText::clock( elapsed ) : QString() },
    { QStringLiteral( "canMute" ), plugins.canMuteSession( session_id ) },
    { QStringLiteral( "muted" ), plugins.isSessionMuted( session_id ) },
    { QStringLiteral( "canOpen" ), !manifest->sessionScreenUrl.isEmpty() },
  };
}

void LiveSessionBar::hangUp()
{
  if( m_sessionId.isNull() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hangs up session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
  m_client.endSession( m_sessionId );
}

void LiveSessionBar::toggleMute()
{
  if( !m_sessionId.isNull() )
    m_client.toggleSessionMuted( m_sessionId ); // its sessionMutedChanged() repaints
}
