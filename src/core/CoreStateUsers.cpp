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

#include "CoreStateUsers.h"
#include "Core.h"
#include "NetworkClassifier.h"

namespace
{

/** What facts() answers for a user Core does not know. */
const UserFacts c_unknownUserFacts;

} // anonymous namespace

CoreStateUsers CoreStateUsers::fromCore( const Core& core )
{
  CoreStateUsers users = containersOf( core );
  users.m_facts.reserve( users.m_remoteUsers.size() );
  for( const User& user : std::as_const( users.m_remoteUsers ) )
    users.m_facts.insert( user.id(), factsOf( core, user ) );
  return users;
}

CoreStateUsers CoreStateUsers::fromCore( const Core& core, const CoreStateUsers& previous, const VNumberSet& changed_user_ids )
{
  CoreStateUsers users = containersOf( core );
  users.m_facts = previous.m_facts;
  for( const VNumber user_id : changed_user_ids )
  {
    const User user = users.m_remoteUsers.find( user_id );
    if( user.isValid() )
      users.m_facts.insert( user_id, factsOf( core, user ) );
    else
      users.m_facts.remove( user_id ); // removed, or never a remote user
  }
  return users;
}

CoreStateUsers CoreStateUsers::containersOf( const Core& core )
{
  CoreStateUsers users;
  users.m_localUser = core.userManager().localUser();
  users.m_remoteUsers = core.userManager().remoteUsers();
  users.m_defaultChatReachableUsers = core.defaultChatReachableUsers();
  users.m_circles = core.circles();
  users.m_circlesLocked = core.isCirclesLocked();
  users.m_circlesOnEveryNetwork = core.circlesOnEveryNetwork();
  users.m_circlesOnEveryNetworkLocked = core.isCirclesOnEveryNetworkLocked();
  users.m_defaultGroup = core.groupManager().defaultGroup();
  users.m_groups = core.groupManager().groups();
  return users;
}

UserFacts CoreStateUsers::factsOf( const Core& core, const User& user )
{
  UserFacts facts;
  const VNumber user_id = user.id();
  facts.effectiveContact = core.effectiveRelationship( user_id ) == User::Contact;
  facts.addableToGroup = core.isAddableToGroup( user_id );
  facts.invitableAsNewContact = core.isInvitableAsNewContact( user_id );
  facts.blocked = core.isUserBlocked( user.privateUuid() );
  facts.notResponding = core.isUserNotResponding( user_id );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  facts.legacy = core.isLegacyPeer( user_id );
#endif
  facts.legacyVersion = core.legacyPeerVersion( user_id );
  facts.legacyPreNative = core.isLegacyPeerPreNative( user_id );
  facts.reportedRelayHop = core.announcedRelayHopFor( user_id );
  facts.nearby = core.isNearby( user_id );
  facts.overBluetooth = core.isOverBluetooth( user_id );
  facts.meshReachable = core.isMeshReachable( user_id );
  facts.meshOnly = core.isReachableOnlyOverMesh( user_id );
  facts.hiddenUntilJudged = core.isHiddenUntilJudged( user_id );
  facts.knownOutOfSight = core.isUserKnownOutOfSight( user_id );
  facts.profileShared = core.canShareProfileWith( user_id );
  facts.relayContact = core.isRelayContact( user_id );
  facts.relationshipNetworkName = core.networkClassifier().classification( user.relationshipNetworkId() ).name;
  facts.linkSuggestion = core.linkSuggestionFor( user_id );
  facts.pendingE2eKey = core.pendingE2eKey( user_id );
  facts.pendingE2eKeySource = core.pendingE2eKeySource( user_id );
  return facts;
}

User CoreStateUsers::findUser( VNumber user_id ) const
{
  return user_id == ID_LOCAL_USER ? m_localUser : m_remoteUsers.find( user_id );
}

User CoreStateUsers::findUserByUuid( const QUuid& uuid ) const
{
  if( uuid.isNull() )
    return User();
  if( m_localUser.privateUuid() == uuid )
    return m_localUser;
  for( const User& user : m_remoteUsers )
  {
    if( user.privateUuid() == uuid )
      return user;
  }
  return User();
}

const UserFacts& CoreStateUsers::facts( VNumber user_id ) const
{
  const auto it = m_facts.constFind( user_id );
  return it == m_facts.cend() ? c_unknownUserFacts : it.value();
}

Group CoreStateUsers::findGroup( VNumber group_id ) const
{
  if( group_id == ID_DEFAULT_CHAT )
    return m_defaultGroup;

  return m_groups.value( group_id );
}

Group CoreStateUsers::findGroupByUuid( const QUuid& group_uuid ) const
{
  if( group_uuid.isNull() )
    return Group();
  if( m_defaultGroup.privateUuid() == group_uuid )
    return m_defaultGroup;
  for( const Group& group : m_groups )
  {
    if( group.privateUuid() == group_uuid )
      return group;
  }
  return Group();
}

QList<Group> CoreStateUsers::customGroups() const
{
  QList<Group> custom_groups;
  for( const Group& group : m_groups )
  {
    if( group.groupType() == Group::CustomGroup )
      custom_groups.append( group );
  }
  return custom_groups;
}

QStringList CoreStateUsers::factsDifferences( const CoreStateUsers& whole ) const
{
  QStringList differences;
  const auto note = [ &differences ]( VNumber user_id, bool differs, const char* fact )
  {
    if( differs )
      differences.append( QStringLiteral( "user %1: %2" ).arg( user_id ).arg( QLatin1String( fact ) ) );
  };
  for( auto it = whole.m_facts.cbegin(); it != whole.m_facts.cend(); ++it )
  {
    const auto mine = m_facts.constFind( it.key() );
    if( mine == m_facts.cend() )
    {
      note( it.key(), true, "no facts" );
      continue;
    }
    const UserFacts& a = mine.value();
    const UserFacts& b = it.value();
    note( it.key(), a.effectiveContact != b.effectiveContact, "effectiveContact" );
    note( it.key(), a.addableToGroup != b.addableToGroup, "addableToGroup" );
    note( it.key(), a.invitableAsNewContact != b.invitableAsNewContact, "invitableAsNewContact" );
    note( it.key(), a.blocked != b.blocked, "blocked" );
    note( it.key(), a.notResponding != b.notResponding, "notResponding" );
    note( it.key(), a.legacy != b.legacy, "legacy" );
    note( it.key(), a.legacyVersion != b.legacyVersion, "legacyVersion" );
    note( it.key(), a.legacyPreNative != b.legacyPreNative, "legacyPreNative" );
    note( it.key(), a.reportedRelayHop != b.reportedRelayHop, "reportedRelayHop" );
    note( it.key(), a.nearby != b.nearby, "nearby" );
    note( it.key(), a.hiddenUntilJudged != b.hiddenUntilJudged, "hiddenUntilJudged" );
    note( it.key(), a.knownOutOfSight != b.knownOutOfSight, "knownOutOfSight" );
    note( it.key(), a.profileShared != b.profileShared, "profileShared" );
    note( it.key(), a.relayContact != b.relayContact, "relayContact" );
    note( it.key(), a.relationshipNetworkName != b.relationshipNetworkName, "relationshipNetworkName" );
  }
  for( auto it = m_facts.cbegin(); it != m_facts.cend(); ++it )
    note( it.key(), !whole.m_facts.contains( it.key() ), "facts of a user Core no longer knows" );
  return differences;
}
