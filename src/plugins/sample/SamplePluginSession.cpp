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

#include "SamplePluginSession.h"
#include "DeliveryClass.h"
#include "PluginHostInterface.h"

#include <QLoggingCategory>

namespace
{
const QByteArray c_echoPrefix = QByteArrayLiteral( "echo:" );
}

SamplePluginSession::SamplePluginSession( PluginHostInterface* host )
  : QObject( nullptr ),
    mp_host( host )
{
  setObjectName( QStringLiteral( "SamplePluginSession" ) );
}

void SamplePluginSession::onStarted( const QList<PluginParticipant>& participants )
{
  m_participants = participants;
  m_participantNames.clear();
  for( const PluginParticipant& participant : participants )
    m_participantNames.append( participant.displayName );
  emit participantNamesChanged();
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "started with" << participants.size() << "participant(s)";
  addLine( tr( "Started with %1." ).arg( m_participantNames.join( QStringLiteral( ", " ) ) ) );
}

void SamplePluginSession::onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes )
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "received sequence" << sequence
                                    << "of" << bytes.size() << "byte(s) from" << qPrintable( from.toString( QUuid::WithoutBraces ) );
  addLine( tr( "%1: %2" ).arg( nameOf( from ), QString::fromUtf8( bytes ) ) );
  if( bytes.startsWith( c_echoPrefix ) )
    return; // an echo already: never answered, or two echoing sessions would ping-pong forever
  mp_host->sendTo( from, c_echoPrefix + bytes, DeliveryClass::Fresh, 0, SendPriority::Chat );
}

void SamplePluginSession::onParticipantPresenceChanged( const QUuid& participant, bool online )
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "participant" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                                    << ( online ? "is online" : "went away" );
  addLine( online ? tr( "%1 is online." ).arg( nameOf( participant ) ) : tr( "%1 went away." ).arg( nameOf( participant ) ) );
}

void SamplePluginSession::onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path )
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "participant" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                                    << "path kind" << static_cast<int>( path.kind ) << "hops" << path.hopCount;
}

void SamplePluginSession::onDeliveryFailed( quint32 sequence )
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "could not deliver sequence" << sequence;
  addLine( tr( "Message %1 could not be delivered." ).arg( sequence ) );
}

void SamplePluginSession::onLiveChannelReady()
{
}

void SamplePluginSession::onLiveChannelClosed()
{
}

void SamplePluginSession::onSuspended()
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "suspended";
}

void SamplePluginSession::onEnded( PluginSessionControlPayload::Reason reason )
{
  qCDebug( mp_host->logCategory() ) << qPrintable( objectName() ) << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "ended with reason" << static_cast<int>( reason );
}

void SamplePluginSession::send( const QString& text )
{
  const QString trimmed = text.trimmed();
  if( trimmed.isEmpty() )
    return;
  const quint32 sequence = mp_host->send( trimmed.toUtf8(), DeliveryClass::Durable, 0, SendPriority::Chat );
  if( sequence == 0 )
  {
    addLine( tr( "Could not send: the session is not running." ) );
    return;
  }
  addLine( tr( "You: %1" ).arg( trimmed ) );
}

void SamplePluginSession::addLine( const QString& line )
{
  m_log.append( line );
  emit logChanged();
}

QString SamplePluginSession::nameOf( const QUuid& participant ) const
{
  for( const PluginParticipant& known : m_participants )
  {
    if( known.userId == participant )
      return known.displayName;
  }
  return participant.toString( QUuid::WithoutBraces );
}
