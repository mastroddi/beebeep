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

#include "Core.h"
#include "JoinedNetwork.h"
#include "Log.h"
#include "LocalNetworks.h"
#include "TextRules.h"

void CoreClient::removeFromList( VNumber user_id, QObject* context, std::function<void( RemovalFromList )> then )
{
  askChanging<RemovalFromList>( CorePublisher::Domain::Users, [ user_id ]( Core& core ) { return core.removeFromList( user_id ); }, context, std::move( then ) );
}

void CoreClient::relayUsers()
{
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::Users;
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::savedDataLoaded, [ this ]() { emit savedDataLoaded(); } );
  // Pictured: who is online is in the state; every listener reads it again at a picture -- UserListModel, ChatListModel,
  // ChatMessageListModel, ManualConnectController, PluginActionsModel.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userConnected, [ this ]( VNumber user_id ) { emit userConnected( user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userDisconnected, [ this ]( VNumber user_id ) { emit userDisconnected( user_id ); } );
  // Pictured: a profile is in the state; every listener reads it again at a picture -- AppController, UserListModel,
  // ChatListModel, ChatMessageListModel, ChatArchiveListModel, E2EIdentityController, LiveSessionBar, ScreenSharingBar,
  // ManualConnectController, PluginActionsModel.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userUpdated, [ this ]( VNumber user_id ) { emit userUpdated( user_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::userRemoved, [ this ]( VNumber user_id ) { emit userRemoved( user_id ); } );
  // Pictured: a group, its members and the room's reach are in the state; at a picture ChatListModel, PluginActionsModel
  // and ChatArchiveListModel read them again, ChatMessageListModel repaints its invitation and poll rows, UserListModel
  // its rows in the room's reach, AppController the reach when it moved.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::groupUpdated, [ this ]( VNumber group_id ) { emit groupUpdated( group_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::groupJoined, [ this ]( VNumber group_id ) { emit groupJoined( group_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::userBlockedChanged, [ this ]( const QUuid& user_uuid, bool blocked ) { emit userBlockedChanged( user_uuid, blocked ); } );
  // Pictured: who answers, through which relay, in sight, nearby are the state's facts; UserListModel reads every row again
  // at a picture (a row's circle sections follow it), ManualConnectController its target's relay.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userNotRespondingChanged, [ this ]( VNumber user_id, bool is_not_responding )
  {
    emit userNotRespondingChanged( user_id, is_not_responding );
  } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userRelayHopChanged, [ this ]( VNumber user_id ) { emit userRelayHopChanged( user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userSightChanged, [ this ]( VNumber user_id ) { emit userSightChanged( user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::nearbyHeard, [ this ]( const QUuid& uuid, VNumber user_id ) { emit nearbyHeard( uuid, user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::nearbyLost, [ this ]( const QUuid& uuid, VNumber user_id ) { emit nearbyLost( uuid, user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::userTransportChanged, [ this ]( VNumber user_id ) { emit userTransportChanged( user_id ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::defaultChatReachChanged, [ this ]( int reach ) { emit defaultChatReachChanged( reach ); } );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::legacyPeersChanged, [ this ]() { emit legacyPeersChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::firstKeysToConfirmChanged, [ this ]() { emit firstKeysToConfirmChanged(); } );
#endif
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::circlesChanged, [ this ]() { emit circlesChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core.localNetworks(), &LocalNetworks::joinedNetworksChanged, [ this ]() { emit joinedNetworksChanged(); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::e2eIdentityMismatchDetected, [ this ]( VNumber user_id, const QByteArray& new_key, TrustSource source )
  {
    emit e2eIdentityMismatchDetected( user_id, new_key, source );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::e2eIdentityUpdateRejected, [ this ]( VNumber user_id, TrustSource source )
  {
    emit e2eIdentityUpdateRejected( user_id, source );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::e2eIdentityKeyChanged, [ this ]( VNumber user_id ) { emit e2eIdentityKeyChanged( user_id ); } );
  // A manual dial, the Users screen's: each step of it.
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::hostNotFound, [ this ]( const QString& host_name ) { emit hostNotFound( host_name ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::manualHostLookedUp, [ this ]( const QString& host_name, const NetworkAddress& network_address )
  {
    emit manualHostLookedUp( host_name, network_address );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::manualDialUnanswered, [ this ]( const NetworkAddress& network_address )
  {
    emit manualDialUnanswered( network_address );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::manualDialRefused, [ this ]( const NetworkAddress& network_address )
  {
    emit manualDialRefused( network_address );
  } );
}

void CoreClient::requestUserProfileDetails( VNumber user_id )
{
  post( [ user_id ]( Core& core ) { core.requestUserProfileDetails( user_id ); } );
}

void CoreClient::setUserRelationship( VNumber user_id, User::Relationship relationship )
{
  post( [ user_id, relationship ]( Core& core ) { (void)core.setUserRelationship( user_id, relationship ); } );
}

void CoreClient::linkContact( VNumber new_id, VNumber old_id )
{
  post( [ new_id, old_id ]( Core& core ) { (void)core.linkContact( new_id, old_id ); } );
}

void CoreClient::keepBoth( VNumber new_id )
{
  post( [ new_id ]( Core& core ) { (void)core.keepBoth( new_id ); } );
}

void CoreClient::associateChat( VNumber from_id, VNumber to_id )
{
  post( [ from_id, to_id ]( Core& core ) { (void)core.associateChat( from_id, to_id ); } );
}

void CoreClient::acknowledgeE2EIdentityMismatch( VNumber user_id, const QByteArray& new_key, TrustSource source, QObject* context, std::function<void()> then )
{
  ask<bool>( [ user_id, new_key, source ]( Core& core )
  {
    core.acknowledgeE2EIdentityMismatch( user_id, new_key, source );
    return true;
  }, context, [ then = std::move( then ) ]( bool ) { then(); } );
}

void CoreClient::confirmE2EKeyChange( VNumber user_id )
{
  post( [ user_id ]( Core& core ) { (void)core.confirmE2EKeyChange( user_id ); } );
}

void CoreClient::refuseE2EKeyChange( VNumber user_id )
{
  post( [ user_id ]( Core& core ) { (void)core.refuseE2EKeyChange( user_id ); } );
}

void CoreClient::askFirstKeysToConfirm( QObject* context, std::function<void( QList<FirstKeyToConfirm> )> then )
{
  ask<QList<FirstKeyToConfirm>>( []( Core& core ) { return core.firstKeysToConfirm(); }, context, std::move( then ) );
}

void CoreClient::confirmAllFirstKeys()
{
  post( []( Core& core ) { (void)core.confirmAllFirstKeys(); } );
}

void CoreClient::askManualDialTarget( const NetworkAddress& address, QObject* context, std::function<void( ManualDialTarget )> then )
{
  ask<ManualDialTarget>( [ address ]( Core& core )
  {
    const QHostAddress host = address.hostAddress();
    ManualDialTarget target;
    target.blocked = core.isNetworkAddressBlocked( host, address.hostPort() );
    target.relayedUserId = core.relayedUserAt( host );
    target.relayHopId = core.relayHopFor( target.relayedUserId );
    for( const JoinedNetwork& network : core.localNetworks().joinedNetworks() )
    {
      for( const QNetworkAddressEntry& entry : network.addressEntries )
      {
        if( entry.ip().protocol() == host.protocol() && host.isInSubnet( entry.ip(), entry.prefixLength() ) )
          target.onOwnNetwork = true;
      }
    }
    return target;
  }, context, std::move( then ) );
}

void CoreClient::createCustomGroup( const QString& name, const QString& color, const GroupRules& rules, QObject* context, std::function<void( VNumber )> then )
{
  ask<VNumber>( [ name, color, rules ]( Core& core )
  {
    const Group group = core.createCustomGroup( name, color );
    if( !group.isValid() )
      return ID_INVALID;
    if( group.rules() != rules )
      (void)core.setGroupRules( group.id(), rules );
    return group.id();
  }, context, std::move( then ) );
}

void CoreClient::inviteOrAddToGroup( VNumber group_id, VNumber user_id, const QString& text, QObject* context, std::function<void( GroupRefusal )> then )
{
  ask<GroupRefusal>( [ group_id, user_id, text ]( Core& core )
  {
    GroupRefusal refusal = GroupRefusal::None;
    if( core.isInvitableAsNewContact( user_id ) )
    {
      const Group group = core.groupManager().findGroup( group_id );
      if( !group.isValid() || group.groupType() != Group::CustomGroup )
        return GroupRefusal::GroupNotFound;
      if( !group.isAdmin( ID_LOCAL_USER ) )
        return GroupRefusal::NotAnAdmin;
      if( group.hasUser( user_id ) )
        return GroupRefusal::AlreadyAMember;
      if( !TextRules::isChatTextWithinLimit( text ) )
        return GroupRefusal::TextTooLong;
      (void)core.setUserRelationship( user_id, User::Contact );
    }
    if( core.inviteOrAddToGroup( group_id, user_id, text, &refusal ) )
      return GroupRefusal::None;
    // Refused with no reason given: still a refusal, never read as one that went.
    return refusal == GroupRefusal::None ? GroupRefusal::GroupNotFound : refusal;
  }, context, std::move( then ) );
}

void CoreClient::withdrawGroupInvitation( VNumber group_id, const QUuid& invitation_id )
{
  post( [ group_id, invitation_id ]( Core& core ) { (void)core.withdrawGroupInvitation( group_id, invitation_id ); } );
}

void CoreClient::addUserToGroup( VNumber group_id, VNumber user_id )
{
  post( [ group_id, user_id ]( Core& core ) { (void)core.addUserToGroup( group_id, user_id ); } );
}

void CoreClient::updateGroupIdentity( VNumber group_id, const QString& name, const QString& color_hex )
{
  post( [ group_id, name, color_hex ]( Core& core ) { (void)core.updateGroupIdentity( group_id, name, color_hex ); } );
}

void CoreClient::updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes )
{
  post( [ group_id, png_bytes ]( Core& core ) { (void)core.updateGroupAvatar( group_id, png_bytes ); } );
}

void CoreClient::leaveGroup( VNumber group_id )
{
  post( [ group_id ]( Core& core ) { core.leaveGroup( group_id ); } );
}

void CoreClient::removeUserFromGroup( VNumber group_id, VNumber user_id )
{
  post( [ group_id, user_id ]( Core& core ) { (void)core.removeUserFromGroup( group_id, user_id ); } );
}

void CoreClient::setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin )
{
  post( [ group_id, user_id, is_admin ]( Core& core ) { (void)core.setGroupAdmin( group_id, user_id, is_admin ); } );
}

void CoreClient::claimGroupAdmin( VNumber group_id )
{
  post( [ group_id ]( Core& core ) { (void)core.claimGroupAdmin( group_id ); } );
}

void CoreClient::setGroupRules( VNumber group_id, const GroupRules& rules )
{
  post( [ group_id, rules ]( Core& core ) { (void)core.setGroupRules( group_id, rules ); } );
}

void CoreClient::askGroupMembersOutOfSightOfEachOther( VNumber group_id, QObject* context, std::function<void( QList<std::pair<VNumber, VNumber>> )> then )
{
  ask<QList<std::pair<VNumber, VNumber>>>( [ group_id ]( Core& core ) { return core.groupMembersOutOfSightOfEachOther( group_id ); }, context, std::move( then ) );
}

void CoreClient::askGroupSightBlockers( VNumber group_id, QObject* context, std::function<void( QHash<VNumber, VNumber> )> then )
{
  ask<QHash<VNumber, VNumber>>( [ group_id ]( Core& core ) { return core.groupSightBlockers( group_id ); }, context, std::move( then ) );
}

void CoreClient::setOfficeEnabled( bool enabled )
{
  post( [ enabled ]( Core& core )
  {
    if( !core.setOfficeEnabled( enabled ) )
      qCDebug( lcUi ) << qPrintable( core.objectName() ) << "Office's master switch unchanged:" << ( core.isOfficeLocked() ? "locked by the administrator" : "already so" );
  } );
}

void CoreClient::setCirclesPaused( bool paused )
{
  post( [ paused ]( Core& core )
  {
    if( !core.setCirclesPaused( paused ) )
      qCDebug( lcUi ) << qPrintable( core.objectName() ) << "the circles' pause unchanged: locked, set by the administrator or already so";
  } );
}

void CoreClient::addCircle( const QString& text )
{
  post( [ text ]( Core& core )
  {
    CircleList circles = core.circleNames();
    CircleRefusal refusal = circles.addNew( text );
    if( refusal == CircleRefusal::None )
      refusal = core.setCircles( circles );
    if( refusal != CircleRefusal::None )
      qCWarning( lcUi ) << qPrintable( core.objectName() ) << "refused a circle asked by the interface:" << static_cast<int>( refusal );
  } );
}

void CoreClient::removeCircle( const QString& text )
{
  post( [ text ]( Core& core )
  {
    CircleList circles = core.circleNames();
    if( !circles.remove( text ) )
      return; // gone already
    const CircleRefusal refusal = core.setCircles( circles );
    if( refusal != CircleRefusal::None )
      qCWarning( lcUi ) << qPrintable( core.objectName() ) << "refused to remove a circle asked by the interface:" << static_cast<int>( refusal );
  } );
}

