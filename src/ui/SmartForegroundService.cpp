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

#include "SmartForegroundService.h"
#include "CoreClient.h"
#include "ForegroundServiceInterface.h"
#include "LiveSessionBar.h"
#include "Log.h"

#include <QCoreApplication>
#include <QDateTime>

namespace
{
  /** At most one change of the count of people online on the notification in this time. */
  constexpr int c_onlineCountUpdateMsecs = 2000;
}

SmartForegroundService::SmartForegroundService( CoreClient& client, ForegroundServiceInterface& service, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_service( service )
{
  setObjectName( QStringLiteral( "SmartForegroundService" ) );
  m_onlineCountTimer.setSingleShot( true );
  m_onlineCountTimer.setInterval( c_onlineCountUpdateMsecs );
  connect( &m_onlineCountTimer, &QTimer::timeout, this, &SmartForegroundService::reconsider );
  connect( &m_client, &CoreClient::sessionStarted, this, &SmartForegroundService::onSessionStarted );
  connect( &m_client, &CoreClient::sessionEnded, this, &SmartForegroundService::onSessionEnded );
}

SmartForegroundService::~SmartForegroundService()
{
  if( m_running )
    m_service.stop();
}

void SmartForegroundService::setRunInBackground( bool run_in_background )
{
  if( m_runInBackground == run_in_background )
    return;
  m_runInBackground = run_in_background;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "run in the background:" << m_runInBackground;
  reconsider();
}

void SmartForegroundService::setInFront( bool in_front )
{
  m_inFront = in_front;
  if( m_inFront )
    reconsider(); // a service wanted and not running starts now
}

void SmartForegroundService::setOnlineCount( int online_count )
{
  if( m_onlineCount == online_count )
    return;
  m_onlineCount = online_count;
  if( m_running && m_sessionId.isNull() && !m_onlineCountTimer.isActive() )
    m_onlineCountTimer.start();
}

bool SmartForegroundService::isRunning() const noexcept
{
  return m_running;
}

ForegroundServiceNotice SmartForegroundService::shownNotice() const
{
  return m_shownNotice;
}

QUuid SmartForegroundService::keptSessionId() const noexcept
{
  return m_sessionId;
}

void SmartForegroundService::onSessionStarted( const PluginSession& session )
{
  const CoreState& state = m_client.state();
  const std::optional<PluginManifest> manifest = state.plugins().findManifest( session.pluginId );
  if( !manifest || !manifest->mode( session.modeId ).needsMicrophone || !m_sessionId.isNull() )
    return;
  const QVariantMap words = LiveSessionBar::describe( state, session.sessionId );
  const qint64 elapsed = state.plugins().sessionElapsedMsecs( session.sessionId );
  ForegroundServiceNotice notice;
  notice.withMicrophone = true;
  notice.sessionId = session.sessionId;
  notice.title = words.value( QStringLiteral( "otherName" ) ).toString();
  notice.text = words.value( QStringLiteral( "stateText" ) ).toString();
  //: A phone's ongoing notification while a call runs: the button that ends it (where the system does not word it).
  notice.actionText = tr( "Hang up" );
  //: The notification channel of a call in progress, as the phone's settings list BeeBEEP's notifications.
  notice.channelName = tr( "Calls in progress" );
  notice.startedAtMsecs = QDateTime::currentMSecsSinceEpoch() - qMax( elapsed, qint64( 0 ) );
  notice.stoppedText = stoppedText();
  if( !m_service.show( notice ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not keep the microphone for session"
                      << qPrintable( session.sessionId.toString( QUuid::WithoutBraces ) ) << "-- it goes on while BeeBEEP is in front";
    return; // whatever ran before runs on
  }
  m_sessionId = session.sessionId;
  setRunning( true );
  m_shownNotice = notice;
  m_onlineCountTimer.stop();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "keeps the microphone for session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) );
}

void SmartForegroundService::onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
{
  Q_UNUSED( reason ) // however it ended, the microphone is no longer needed
  if( session_id != m_sessionId )
    return;
  m_sessionId = QUuid();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "gives back the microphone of session" << qPrintable( session_id.toString( QUuid::WithoutBraces ) );
  reconsider();
}

ForegroundServiceNotice SmartForegroundService::runningNotice() const
{
  ForegroundServiceNotice notice;
  notice.title = QCoreApplication::applicationName();
  if( m_onlineCount > 0 )
    //: A phone's ongoing notification while BeeBEEP runs in the background: the people reachable now.
    notice.text = tr( "%n person(s) online", "", m_onlineCount );
  else
    //: A phone's ongoing notification while BeeBEEP runs in the background, nobody reachable now.
    notice.text = tr( "Nobody online" );
  //: A phone's ongoing notification while BeeBEEP runs in the background: the button that closes BeeBEEP.
  notice.actionText = tr( "Quit" );
  //: The notification channel of BeeBEEP running in the background, as the phone's settings list BeeBEEP's notifications.
  notice.channelName = tr( "Running in the background" );
  notice.stoppedText = stoppedText();
  return notice;
}

QString SmartForegroundService::stoppedText()
{
  //: A phone's notification after the system ended BeeBEEP while it ran in the background: nothing runs until the person opens it again.
  return tr( "BeeBEEP closed - tap to open it again" );
}

void SmartForegroundService::reconsider()
{
  if( !m_sessionId.isNull() )
    return; // the session's notice holds until its end
  if( !m_runInBackground )
  {
    if( m_running )
    {
      m_onlineCountTimer.stop();
      m_service.stop();
      qCDebug( lcUi ) << qPrintable( objectName() ) << "stopped the service";
      setRunning( false );
    }
    return;
  }
  const ForegroundServiceNotice notice = runningNotice();
  if( m_running && m_shownNotice == notice )
    return;
  if( !m_running && !m_inFront )
    return; // a start waits for BeeBEEP in front
  if( !m_service.show( notice ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "the system refused the service's notice -- tried again when BeeBEEP is next in front";
    return;
  }
  if( !m_running )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "runs the service in the background";
  setRunning( true );
  m_shownNotice = notice;
}

void SmartForegroundService::setRunning( bool running )
{
  if( m_running == running )
    return;
  m_running = running;
  emit runningChanged( m_running );
}
