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


#include "EchoTestPluginSession.h"
#include "DeliveryClass.h"
#include "EchoTestLiveProbe.h"
#include "PluginHostInterface.h"

#include <QLoggingCategory>

const QByteArray EchoTestPluginSession::c_echoPrefix = QByteArrayLiteral( "echo:" );

EchoTestPluginSession::EchoTestPluginSession( PluginHostInterface* host, bool with_probe, bool can_mute )
  : mp_host( host ),
    mp_probe( with_probe ? std::make_unique<EchoTestLiveProbe>( host ) : nullptr ),
    m_canMute( can_mute )
{
}

void EchoTestPluginSession::setSessionOption( const QString& option_id, bool on )
{
  if( on )
    m_optionsOn.insert( option_id );
  else
    m_optionsOn.remove( option_id );
}

void EchoTestPluginSession::setMuted( bool muted )
{
  if( m_canMute )
    m_muted = muted;
}

EchoTestPluginSession::~EchoTestPluginSession() = default;

QObject* EchoTestPluginSession::stateObject()
{
  return mp_probe.get();
}

void EchoTestPluginSession::onLiveFrameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
{
  if( mp_probe )
    mp_probe->onFrame( from, stream_id, sequence, timestamp_msecs, bytes );
}

void EchoTestPluginSession::onStarted( const QList<PluginParticipant>& participants )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "started with" << participants.size() << "participant(s)";
}

void EchoTestPluginSession::onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "received sequence" << sequence
                                    << "of" << bytes.size() << "byte(s) from" << qPrintable( from.toString( QUuid::WithoutBraces ) );
  if( bytes.startsWith( c_echoPrefix ) )
    return; // an echo of ours, or of another echo plugin: never answered, or two would ping-pong forever
  mp_host->sendTo( from, c_echoPrefix + bytes, DeliveryClass::Fresh, 0, SendPriority::Chat );
}

void EchoTestPluginSession::onParticipantPresenceChanged( const QUuid& participant, bool online )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "participant" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                                    << ( online ? "is online" : "went away" );
}

void EchoTestPluginSession::onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "participant" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                                    << "path kind" << static_cast<int>( path.kind ) << "hops" << path.hopCount;
}

void EchoTestPluginSession::onDeliveryFailed( quint32 sequence )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "could not deliver sequence" << sequence;
}

void EchoTestPluginSession::onLiveChannelReady()
{
}

void EchoTestPluginSession::onLiveChannelClosed()
{
}

void EchoTestPluginSession::onSuspended()
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "suspended";
}

void EchoTestPluginSession::onEnded( PluginSessionControlPayload::Reason reason )
{
  qCDebug( mp_host->logCategory() ) << "EchoTestPluginSession" << qPrintable( mp_host->sessionId().toString( QUuid::WithoutBraces ) ) << "ended:" << qPrintable( PluginSessionControlPayload::reasonToString( reason ) );
}
