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


#include "PluginHostSessionEndpoint.h"
#include "PluginHost.h"
#include "ThreadsLeftRunning.h"

PluginHostSessionEndpoint::PluginHostSessionEndpoint( PluginHost& host, const QUuid& session_id )
  : m_host( host )
  , m_sessionId( session_id )
{
}

QUuid PluginHostSessionEndpoint::sessionId() const
{
  return m_sessionId;
}

QUuid PluginHostSessionEndpoint::localUserId() const
{
  return m_host.localUserId();
}

QList<PluginParticipant> PluginHostSessionEndpoint::participants() const
{
  return m_host.sessionParticipants( m_sessionId );
}

quint32 PluginHostSessionEndpoint::send( const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority )
{
  return m_host.sendFromSession( m_sessionId, QUuid(), bytes, delivery_class, deadline_msecs, priority );
}

quint32 PluginHostSessionEndpoint::sendTo( const QUuid& participant, const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority )
{
  return m_host.sendFromSession( m_sessionId, participant, bytes, delivery_class, deadline_msecs, priority );
}

PluginParticipantPath PluginHostSessionEndpoint::pathTo( const QUuid& participant ) const
{
  return m_host.pathInSession( m_sessionId, participant );
}

LiveChannel* PluginHostSessionEndpoint::liveChannel() const
{
  return m_host.liveChannelForSession( m_sessionId );
}

void PluginHostSessionEndpoint::notify( const QString& title, const QString& text )
{
  m_host.notifyFromSession( m_sessionId, title, text );
}

void PluginHostSessionEndpoint::end( PluginSessionControlPayload::Reason reason )
{
  m_host.endSession( m_sessionId, reason );
}

void PluginHostSessionEndpoint::suspend()
{
  m_host.suspendSession( m_sessionId );
}

void PluginHostSessionEndpoint::setDataHeld( bool held )
{
  m_host.setSessionDataHeld( m_sessionId, held );
}

void PluginHostSessionEndpoint::notifyMutedChanged()
{
  m_host.notifySessionMutedChanged( m_sessionId );
}

QString PluginHostSessionEndpoint::settingsGroup() const
{
  return m_host.settingsGroupForSession( m_sessionId );
}

const QLoggingCategory& PluginHostSessionEndpoint::logCategory() const
{
  return m_host.logCategoryForSession( m_sessionId );
}

QVariant PluginHostSessionEndpoint::setting( const QString& key, const QVariant& default_value ) const
{
  return m_host.settingForSession( m_sessionId, key, default_value );
}

void PluginHostSessionEndpoint::setSetting( const QString& key, const QVariant& value )
{
  m_host.setSettingForSession( m_sessionId, key, value );
}

QUuid PluginHostSessionEndpoint::inviterId() const
{
  return m_host.sessionInviter( m_sessionId );
}

void PluginHostSessionEndpoint::sendToGuiPart( const QVariant& value )
{
  m_host.sendToGuiPart( m_sessionId, value );
}

bool PluginHostSessionEndpoint::makesGuiParts() const
{
  return m_host.makesGuiParts();
}

QByteArray PluginHostSessionEndpoint::chosenAudioDeviceId( bool input ) const
{
  return m_host.chosenAudioDeviceId( input );
}

void PluginHostSessionEndpoint::noteThreadLeftRunning()
{
  ThreadsLeftRunning::note();
}
