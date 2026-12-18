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


#include "CoreClient.h"

#include "ClockGuard.h"
#include "Core.h"
#include "PluginHost.h"
#include "PluginInterface.h"

void CoreClient::relayPlugins()
{
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::Plugins;
  PluginHost* host = &m_core.pluginHost();
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::registryChanged, [ this ]() { emit registryChanged(); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::sessionStarted, [ this ]( const PluginSession& session ) { emit sessionStarted( session ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::sessionEnded, [ this ]( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
  {
    emit sessionEnded( session_id, reason );
  } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::sessionSuspended, [ this ]( const QUuid& session_id ) { emit sessionSuspended( session_id ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::inviteReceived, [ this ]( const ChatMessage& message, const QString& auto_answer )
  {
    emit inviteReceived( message, auto_answer );
  } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::loadNoticeAdded, [ this ]( const PluginLoadNotice& notice ) { emit loadNoticeAdded( notice ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::loadNoticesRemoved, [ this ]() { emit loadNoticesRemoved(); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::invitingStarted, [ this ]( const QUuid& session_id ) { emit invitingStarted( session_id ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::inviteAnswered, [ this ]( const QUuid& session_id, const QUuid& user_id, PluginInviteRecord::State state )
  {
    emit inviteAnswered( session_id, user_id, state );
  } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::participantPresenceChanged, [ this ]( const QUuid& session_id, const QUuid& participant, bool online )
  {
    emit participantPresenceChanged( session_id, participant, online );
  } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::sessionMutedChanged, [ this ]( const QUuid& session_id ) { emit sessionMutedChanged( session_id ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::sessionOptionChanged, [ this ]( const QUuid& session_id, const QString& option_id )
  {
    emit sessionOptionChanged( session_id, option_id );
  } );
  // Whether the move is news to resume, judged as Core emits: a session
  // started or set aside later in the same turn must not change the answer.
  m_relays << m_publisher.relayJudged( c_domain, host, &PluginHost::dataWaitingForSession,
                                       [ host ]( const QUuid& session_id, const QUuid& ) { return host->isWaitingDataNews( session_id ); },
                                       [ this ]( const QUuid& session_id, const QUuid& from, bool is_news ) { emit dataWaitingForSession( session_id, from, is_news ); } );
  m_relays << m_publisher.relay( c_domain, host, &PluginHost::notificationRequested,
                                 [ this ]( const QUuid& session_id, const QString& plugin_id, const QString& title, const QString& text )
  {
    emit notificationRequested( session_id, plugin_id, title, text );
  } );
  // **Deliberately not a relay**: a GUI part's values (a frame) are not state and must not wait for the turn's end;
  // queued, so that they arrive alike whether Core runs on this thread or its own.
  m_relays << connect( host, &PluginHost::guiPartMessage, this, [ this ]( const QUuid& session_id, const QVariant& value ) { emit guiPartMessage( session_id, value ); },
                       Qt::QueuedConnection );
}

void CoreClient::endSession( const QUuid& session_id )
{
  post( [ session_id ]( Core& core ) { core.pluginHost().endSession( session_id, PluginSessionControlPayload::Reason::Ended ); } );
}

void CoreClient::suspendSession( const QUuid& session_id )
{
  post( [ session_id ]( Core& core ) { core.pluginHost().suspendSession( session_id ); } );
}

void CoreClient::setGamesTurnedOff( bool turned_off )
{
  post( [ turned_off ]( Core& core ) { core.pluginHost().setGamesTurnedOff( turned_off ); } );
}

void CoreClient::setPluginTurnedOff( const QString& plugin_id, bool turned_off )
{
  post( [ plugin_id, turned_off ]( Core& core ) { core.pluginHost().setPluginTurnedOff( plugin_id, turned_off ); } );
}

void CoreClient::resumeSession( const QUuid& session_id )
{
  post( [ session_id ]( Core& core ) { core.pluginHost().resumeSession( session_id ); } );
}

void CoreClient::startWithAccepted( const QUuid& session_id )
{
  post( [ session_id ]( Core& core ) { core.pluginHost().startWithAccepted( session_id ); } );
}

void CoreClient::toggleSessionMuted( const QUuid& session_id )
{
  post( [ session_id ]( Core& core )
  {
    PluginHost& host = core.pluginHost();
    host.setSessionMuted( session_id, !host.isSessionMuted( session_id ) ); // its sessionMutedChanged() publishes
  } );
}

void CoreClient::setSessionOption( const QUuid& session_id, const QString& option_id, bool on )
{
  post( [ session_id, option_id, on ]( Core& core ) { core.pluginHost().setSessionOption( session_id, option_id, on ); } );
}

void CoreClient::askInvitableUsers( const QString& plugin_id, const QString& mode_id, QObject* context, std::function<void( QList<PluginInviteCandidate> )> then )
{
  ask<QList<PluginInviteCandidate>>( [ plugin_id, mode_id ]( Core& core ) { return core.pluginHost().invitableUsers( plugin_id, mode_id ); }, context, std::move( then ) );
}

void CoreClient::askInviteVerdicts( const QList<QUuid>& user_uuids, QObject* context, std::function<void( PluginInviteVerdicts )> then )
{
  ask<PluginInviteVerdicts>( [ user_uuids ]( Core& core )
  {
    const PluginHost& host = core.pluginHost();
    PluginInviteVerdicts verdicts;
    for( const PluginInterface* plugin : host.plugins() )
    {
      const PluginManifest manifest = plugin->manifest();
      for( const PluginMode& mode : manifest.modes )
      {
        QHash<QUuid, SmartPluginInvitePolicy::Verdict>& of_mode = verdicts[ { manifest.id, mode.id } ];
        for( const QUuid& user_uuid : user_uuids )
          of_mode.insert( user_uuid, host.inviteVerdict( manifest.id, mode.id, user_uuid ) );
      }
    }
    return verdicts;
  }, context, std::move( then ) );
}

void CoreClient::startInviting( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& invitees, QObject* context, std::function<void( PluginInviteOutcome )> then )
{
  ask<PluginInviteOutcome>( [ plugin_id, mode_id, invitees ]( Core& core )
  {
    // "Add and go on": whoever is not a contact yet and would count as one is added first, in the same step.
    const QList<QUuid> added = core.addContactsToGoOn( invitees );
    PluginInviteOutcome outcome = core.pluginHost().startInviting( plugin_id, mode_id, invitees );
    outcome.addedAsContacts = added;
    return outcome;
  }, context, std::move( then ) );
}

void CoreClient::playAlone( const QString& plugin_id, const QString& mode_id, QObject* context, std::function<void( std::pair<QUuid, bool> )> then )
{
  ask<std::pair<QUuid, bool>>( [ plugin_id, mode_id ]( Core& core )
  {
    bool already_running = false;
    const QUuid session_id = core.pluginHost().playAlone( plugin_id, mode_id, &already_running );
    return std::pair<QUuid, bool>{ session_id, already_running };
  }, context, std::move( then ) );
}

void CoreClient::answerPluginInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, bool accept, QObject* context,
                                         std::function<void( std::pair<bool, bool> )> then )
{
  ask<std::pair<bool, bool>>( [ inviter_uuid, invitation, accept ]( Core& core )
  {
    PluginHost& host = core.pluginHost();
    if( host.answerInvitation( inviter_uuid, invitation, accept ) )
      return std::pair<bool, bool>{ true, false };
    // Over: expired on Core's trusted clock, ended there, or put together without this side.
    const PluginSession record = host.session( invitation.sessionId );
    const bool over = ( invitation.expiresAt.isValid() && invitation.expiresAt <= core.clockGuard().nowUtc() ) || record.isEnded()
                      || ( record.sessionId == invitation.sessionId && !record.isInviting() );
    return std::pair<bool, bool>{ false, over };
  }, context, std::move( then ) );
}

void CoreClient::askInvokeSession( const QUuid& session_id, const QString& name, const QVariantList& args, QObject* context, std::function<void( PluginInvokeResult )> then )
{
  ask<PluginInvokeResult>( [ session_id, name, args ]( Core& core ) { return core.pluginHost().invokeSessionMethod( session_id, name, args ); }, context, std::move( then ) );
}

void CoreClient::askPluginInterface( const QString& plugin_id, QObject* context, std::function<void( PluginInterface* )> then )
{
  ask<PluginInterface*>( [ plugin_id ]( Core& core ) { return core.pluginHost().findPlugin( plugin_id ); }, context, std::move( then ) );
}

void CoreClient::sendToSession( const QUuid& session_id, const QVariant& value )
{
  post( [ session_id, value ]( Core& core ) { core.pluginHost().deliverGuiPartMessage( session_id, value ); } );
}

void CoreClient::setMakesGuiParts( bool makes )
{
  post( [ makes ]( Core& core ) { core.pluginHost().setMakesGuiParts( makes ); } );
}

void CoreClient::setMicrophoneMissing( bool missing )
{
  post( [ missing ]( Core& core ) { core.pluginHost().setMicrophoneMissing( missing ); } );
}

void CoreClient::setChosenAudioDevices( const QByteArray& microphone_id, const QByteArray& speaker_id )
{
  post( [ microphone_id, speaker_id ]( Core& core ) { core.pluginHost().setChosenAudioDevices( microphone_id, speaker_id ); } );
}
