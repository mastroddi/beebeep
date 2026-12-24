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

#include "UserListModel.h"

#include "BirthDateRules.h"
#include "CoreClient.h"
#include "ShownPresence.h"
#include "ShownRowValues.h"
#include "TextRules.h"
#include "NetworkAddress.h"

#include <QHostAddress>

#include <algorithm>

namespace
{

/** The console's word for origin, which ContactDetailScreen.qml reads. */
QString relationshipOriginName( User::RelationshipOrigin origin )
{
  switch( origin )
  {
  case User::Manual:
    return QStringLiteral( "Manual" );
  default:
    return QStringLiteral( "Undecided" );
  }
}

}

QString UserListModel::displayNameOf( const User& user )
{
  const QString display_name = user.profile().displayName();
  return display_name.isEmpty() ? tr( "Connecting…" ) : display_name;
}

UserListModel::UserListModel( CoreClient& client, QObject* parent )
 : QAbstractListModel( parent ),
   m_client( client )
{
  setObjectName( QStringLiteral( "UserListModel" ) );

  reload();
  mp_shownRows = new ShownRowValues( *this, UserIdRole, { DisplayNameRole, ColorHexRole, IsOnlineRole, AvatarVersionRole, LastConnectionRole,
                                                          IsContactRole, IsEffectiveContactRole, ContactSuspendedRole, IsLegacyRole,
                                                          IsAddableToGroupRole, IsFavoriteRole, IsBlockedRole, IsNotRespondingRole,
                                                          LegacyVersionRole, RelayNameRole, InDefaultChatReachRole, IsReachedThroughRelayRole,
                                                          IsReachableRole, IsInvitableAsNewContactRole, IsGroupCandidateRole, IsNearbyRole,
                                                          PresenceRole, DeviceNameRole } );

  connect( &m_client, &CoreClient::userConnected, this, &UserListModel::refreshUser );
  connect( &m_client, &CoreClient::userDisconnected, this, &UserListModel::refreshUser );
  connect( &m_client, &CoreClient::userUpdated, this, [ this ]( VNumber user_id )
  {
    if( user_id != ID_LOCAL_USER )
      refreshUser( user_id );
  } );
  connect( &m_client, &CoreClient::userRemoved, this, &UserListModel::removeUserRow );
  // After a hold the presence, profile, reach, sight and nearby signals were dropped: every user's row is read again from
  // the state, each patched in place, added or removed (a patched row's circle sections follow), the counts announced once.
  connect( &m_client, &CoreClient::pictureApplied, this, [ this ]( const CoreState& )
  {
    bool rows_changed = false;
    for( const User& user : users().remoteUsers() )
      rows_changed = patchUser( user.id(), Repaint::ChangedRoles ) || rows_changed;
    emit onlineCountChanged();
    if( rows_changed )
      emit countChanged();
    refreshDefaultChatReach(); // what it compares with follows the state
    if( rowCount() > 0 )
      emit dataChanged( index( 0 ), index( rowCount() - 1 ), { StateCaughtUpRole } );
  } );
  connect( &m_client, &CoreClient::savedDataLoaded, this, &UserListModel::reload );
  connect( &m_client, &CoreClient::joinedNetworksChanged, this, &UserListModel::refreshRelationships );
  connect( &m_client, &CoreClient::userBlockedChanged, this, [ this ]( const QUuid& user_uuid, bool )
  {
    const int row = rowForUser( users().findUserByUuid( user_uuid ).id() );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { IsBlockedRole, IsAddableToGroupRole, IsInvitableAsNewContactRole, IsGroupCandidateRole } );
  } );
  // A 5.x contact known while offline: no userConnected() follows, so the rows say it themselves.
  connect( &m_client, &CoreClient::legacyPeersChanged, this, &UserListModel::refreshLegacy );
  // Runtime only, never a User field: the row repaints, nothing else changes.
  connect( &m_client, &CoreClient::userNotRespondingChanged, this, [ this ]( VNumber user_id, bool )
  {
    const int row = rowForUser( user_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { IsNotRespondingRole } );
  } );
  // Reached only through a relay, or no longer: the row and a chat's header say it.
  connect( &m_client, &CoreClient::userRelayHopChanged, this, [ this ]( VNumber user_id )
  {
    const int row = rowForUser( user_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { RelayNameRole, IsReachedThroughRelayRole, IsReachableRole } ); // the row moves level at once
    emit onlineCountChanged();
  } );
  // Out of our sight or back in, by what it declared: no role of the row, but its circle section (UserCircleSectionModel) moves.
  connect( &m_client, &CoreClient::userSightChanged, this, [ this ]( VNumber user_id )
  {
    const int row = rowForUser( user_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ) );
  } );
  // Heard over Bluetooth or no longer: a hint the row and a chat's header say, never a status.
  connect( &m_client, &CoreClient::nearbyHeard, this, &UserListModel::refreshNearby );
  connect( &m_client, &CoreClient::nearbyLost, this, &UserListModel::refreshNearby );
  connect( &m_client, &CoreClient::userTransportChanged, this, &UserListModel::refreshTransport );
  connect( this, &UserListModel::onlineCountChanged, this, &UserListModel::nearbyCountChanged ); // a row online is no longer counted nearby
  // In the room's reach or out of it: the list from BEEP's header follows.
  m_defaultChatReach = users().defaultChatReachableUsers();
  connect( &m_client, &CoreClient::defaultChatReachChanged, this, &UserListModel::refreshDefaultChatReach );
}

int UserListModel::rowCount( const QModelIndex& parent ) const
{
  if( parent.isValid() )
    return 0;

  return m_userIds.size();
}

QVariant UserListModel::data( const QModelIndex& index, int role ) const
{
  if( !index.isValid() || index.row() < 0 || index.row() >= m_userIds.size() )
    return QVariant();

  const CoreStateUsers& users = this->users();
  const User user = users.findUser( m_userIds.at( index.row() ) );
  const UserFacts& facts = users.facts( user.id() );

  switch( role )
  {
  case UserIdRole:         return QVariant::fromValue( user.id() );
  case DisplayNameRole:    return displayNameOf( user );
  case ColorHexRole:       return user.profile().color();
  case IsOnlineRole:       return user.status() == User::Online;
  case AvatarVersionRole:  return user.avatar().lastModified().isValid() ? user.avatar().lastModified().toMSecsSinceEpoch() : qint64( 0 );
  case LastConnectionRole: return user.lastConnection().isValid() ? user.lastConnection() : QVariant();
  case IsContactRole:      return user.relationship() == User::Contact;
  case IsEffectiveContactRole: return facts.effectiveContact;
  case ContactSuspendedRole: return user.isContactSuspendedByKeyChange();
  case IsLegacyRole:       return facts.legacy;
  case IsAddableToGroupRole: return facts.addableToGroup;
  case IsInvitableAsNewContactRole: return facts.invitableAsNewContact;
  case IsGroupCandidateRole: return facts.addableToGroup || facts.invitableAsNewContact;
  case IsFavoriteRole:     return user.isFavorite();
  case IsBlockedRole:      return facts.blocked;
  case IsNotRespondingRole: return user.status() == User::Online && facts.notResponding;
  case LegacyVersionRole:  return facts.legacyVersion;
  case RelayNameRole:      return relayNameOf( user.id() );
  case InDefaultChatReachRole: return users.defaultChatReachableUsers().contains( user.id() );
  case IsReachedThroughRelayRole: return facts.reportedRelayHop != ID_INVALID;
  case IsReachableRole:    return user.status() == User::Online || facts.reportedRelayHop != ID_INVALID;
  case IsNearbyRole:       return facts.nearby;
  case PresenceRole:       return ShownPresence::keyOf( user, facts );
  case IsOverBluetoothRole: return facts.overBluetooth;
  case IsGroupRole:        return false;
  case MemberCountRole:    return 0;
  case DeviceNameRole:     return facts.blocked ? QString() : user.systemInfo().localHostName();
  case HasOwnNameRole:     return TextRules::isOwnName( user.profile().displayName(), user.privateUuid() );
  default:                 return QVariant();
  }
}

QString UserListModel::relayNameOf( VNumber user_id ) const
{
  const VNumber hop_id = users().facts( user_id ).reportedRelayHop;
  return hop_id == ID_INVALID ? QString() : displayNameOf( users().findUser( hop_id ) );
}

QHash<int, QByteArray> UserListModel::roleNames() const
{
  return sharedRoleNames();
}

QHash<int, QByteArray> UserListModel::sharedRoleNames()
{
  return {
    { UserIdRole, "userId" },
    { DisplayNameRole, "displayName" },
    { ColorHexRole, "colorHex" },
    { IsOnlineRole, "isOnline" },
    { AvatarVersionRole, "avatarVersion" },
    { LastConnectionRole, "lastConnection" },
    { IsContactRole, "isContact" },
    { IsEffectiveContactRole, "isEffectiveContact" },
    { ContactSuspendedRole, "contactSuspended" },
    { IsLegacyRole, "isLegacy" },
    { IsAddableToGroupRole, "isAddableToGroup" },
    { IsFavoriteRole, "isFavorite" },
    { IsBlockedRole, "isBlocked" },
    { IsNotRespondingRole, "isNotResponding" },
    { LegacyVersionRole, "legacyVersion" },
    { RelayNameRole, "relayName" },
    { InDefaultChatReachRole, "inDefaultChatReach" },
    { IsReachedThroughRelayRole, "isReachedThroughRelay" },
    { IsReachableRole, "isReachable" },
    { IsInvitableAsNewContactRole, "isInvitableAsNewContact" },
    { IsGroupCandidateRole, "isGroupCandidate" },
    { IsNearbyRole, "isNearby" },
    { PresenceRole, "presence" },
    { IsOverBluetoothRole, "isOverBluetooth" },
    { IsGroupRole, "isGroup" },
    { MemberCountRole, "memberCount" },
    { HasOwnNameRole, "hasOwnName" },
    { DeviceNameRole, "deviceName" },
  };
}

int UserListModel::onlineCount() const
{
  const CoreStateUsers& users = this->users();
  return static_cast<int>( std::ranges::count_if( m_userIds, [ &users ]( VNumber user_id )
  {
    return users.findUser( user_id ).status() == User::Online || users.facts( user_id ).reportedRelayHop != ID_INVALID;
  } ) );
}

int UserListModel::nearbyCount() const
{
  const CoreStateUsers& users = this->users();
  return static_cast<int>( std::ranges::count_if( m_userIds, [ &users ]( VNumber user_id )
  {
    const UserFacts& facts = users.facts( user_id );
    return facts.nearby && users.findUser( user_id ).status() != User::Online && facts.reportedRelayHop == ID_INVALID;
  } ) );
}

QString UserListModel::operatingSystemName( const QString& product_type )
{
  if( product_type.isEmpty() )
    return QString();
  if( product_type == QLatin1String( "android" ) )
    return QStringLiteral( "Android" );
  if( product_type == QLatin1String( "ios" ) )
    return QStringLiteral( "iOS" );
  if( product_type == QLatin1String( "macos" ) )
    return QStringLiteral( "macOS" );
  if( product_type == QLatin1String( "windows" ) )
    return QStringLiteral( "Windows" );
  return QStringLiteral( "Linux" );
}

QVariantMap UserListModel::userAsMap( VNumber user_id ) const
{
  const CoreStateUsers& users = this->users();
  const User user = users.findUser( user_id );
  if( !user.isValid() )
    return {};

  const UserFacts& facts = users.facts( user.id() );
  const QDateTime& avatar_last_modified = user.avatar().lastModified();
  const bool is_effective_contact = facts.effectiveContact;
  const UserPreferences::RelayMode local_relay_mode = users.localUser().preferences().relayMode();
  const bool relays_through_you = local_relay_mode == UserPreferences::RelayMode::Everyone
    || ( local_relay_mode == UserPreferences::RelayMode::ContactsOnly && facts.relayContact );

  return {
    { QStringLiteral( "userId" ), QVariant::fromValue( user.id() ) },
    { QStringLiteral( "displayName" ), displayNameOf( user ) },
    { QStringLiteral( "firstName" ), user.profile().firstName() },
    { QStringLiteral( "lastName" ), user.profile().lastName() },
    { QStringLiteral( "birthDate" ), BirthDateRules::toIsoText( user.profile().birthDate() ) }, // ISO text, never a JS Date (BirthDateRules)
    { QStringLiteral( "email" ), user.profile().email() },
    { QStringLiteral( "phoneNumber" ), user.profile().phoneNumber() },
    { QStringLiteral( "location" ), user.profile().location() },
    { QStringLiteral( "info" ), user.profile().info() },
    { QStringLiteral( "colorHex" ), user.profile().color() },
    { QStringLiteral( "isOnline" ), user.status() == User::Online },
    // Out of our circles by what it declared lately: a group's "Not
    // visible to you", no recipient of what we write there.
    { QStringLiteral( "outOfSight" ), facts.knownOutOfSight },
    // Of its circles only those it shares with us, in our spelling and
    // order, never the others it is in; for the local user, all of ours.
    { QStringLiteral( "circles" ), users.circles().sharedWith( user.preferences().circles() ).texts() },
    { QStringLiteral( "notResponding" ), user.status() == User::Online && facts.notResponding },
    { QStringLiteral( "isLegacy" ), facts.legacy },
    { QStringLiteral( "legacyVersion" ), facts.legacyVersion },
    { QStringLiteral( "legacyPreNative" ), facts.legacyPreNative },
    { QStringLiteral( "legacyTooOld" ), facts.legacyTooOld },
    { QStringLiteral( "relayName" ), relayNameOf( user.id() ) },
    { QStringLiteral( "nearby" ), facts.nearby },
    { QStringLiteral( "presence" ), ShownPresence::keyOf( user, facts ) },
    { QStringLiteral( "overBluetooth" ), facts.overBluetooth },
    { QStringLiteral( "avatarVersion" ), avatar_last_modified.isValid() ? avatar_last_modified.toMSecsSinceEpoch() : qint64( 0 ) },
    { QStringLiteral( "lastConnection" ), user.lastConnection().isValid() ? QVariant( user.lastConnection() ) : QVariant() },
    { QStringLiteral( "participatesInDefaultChat" ), user.preferences().participatesInDefaultChat() },
    { QStringLiteral( "acceptsFileTransfers" ), user.preferences().acceptsFileTransfers() },
    { QStringLiteral( "acceptsVoiceMessages" ), user.preferences().acceptsVoiceMessages() },
    { QStringLiteral( "appVersion" ), user.systemInfo().appVersion() },
    { QStringLiteral( "operatingSystemName" ), operatingSystemName( user.systemInfo().operatingSystem() ) },
    { QStringLiteral( "deviceName" ), user.systemInfo().localHostName() },
    // Only while a link of ours reaches them there: through a relay or over Bluetooth there is none, and the last one
    // of who is offline may be somebody else's by now.
    { QStringLiteral( "ipAddress" ), user.status() == User::Online && facts.reportedRelayHop == ID_INVALID && !facts.overBluetooth
                                       && user.networkAddress().isHostAddressValid() ? user.networkAddress().hostAddress().toString() : QString() },
    { QStringLiteral( "isContact" ), user.relationship() == User::Contact },
    // The Contact BeeBEEP suggests this new identity may be: the chat's line asks.
    { QStringLiteral( "linkSuggestionId" ), QVariant::fromValue( facts.linkSuggestion ) },
    { QStringLiteral( "linkSuggestionName" ), facts.linkSuggestion == ID_INVALID ? QString() : displayNameOf( users.findUser( facts.linkSuggestion ) ) },
    { QStringLiteral( "isBlocked" ), facts.blocked },
    { QStringLiteral( "isEffectiveContact" ), is_effective_contact },
    { QStringLiteral( "relationshipOrigin" ), relationshipOriginName( user.relationshipOrigin() ) },
    { QStringLiteral( "contactByPolicy" ), facts.contactByPolicy },
    { QStringLiteral( "contactSuspended" ), user.isContactSuspendedByKeyChange() },
    { QStringLiteral( "seesProfileDetails" ), facts.profileShared },
    { QStringLiteral( "relaysThroughYou" ), relays_through_you },
    { QStringLiteral( "filesDownloadAutomatically" ), is_effective_contact && users.localUser().preferences().acceptsFileTransfers() },
    // How the pinned key came to be trusted: ContactDetailScreen's
    // "Identity" row. "none" while no key is pinned.
    { QStringLiteral( "trustSource" ), user.e2ePublicKey().isEmpty() ? QStringLiteral( "none" )
                                       : user.trustLevel() == User::Verified ? QStringLiteral( "verified" )
                                       : !user.introducedBy().isNull() ? QStringLiteral( "introduced" ) : QStringLiteral( "unverified" ) },
    { QStringLiteral( "introducedByName" ), user.introducedBy().isNull() ? QString()
                                            : users.findUserByUuid( user.introducedBy() ).profile().displayName() },
  };
}

void UserListModel::requestProfileDetails( VNumber user_id )
{
  m_client.requestUserProfileDetails( user_id );
}

void UserListModel::setContact( VNumber user_id, bool contact )
{
  m_client.setUserRelationship( user_id, contact ? User::Contact : User::Discovered );
}

void UserListModel::linkContact( VNumber new_id, VNumber old_id )
{
  m_client.linkContact( new_id, old_id );
}

void UserListModel::keepBoth( VNumber new_id )
{
  m_client.keepBoth( new_id );
}

void UserListModel::associateChat( VNumber from_id, VNumber to_id )
{
  m_client.associateChat( from_id, to_id );
}

QVariantList UserListModel::otherPeople( VNumber user_id ) const
{
  const CoreStateUsers& users = this->users();
  QList<User> candidates;
  for( const User& user : users.remoteUsers() )
  {
    if( user.id() == user_id || user.isHidden() || users.facts( user.id() ).blocked )
      continue;
    candidates.append( user );
  }
  std::ranges::sort( candidates, []( const User& left, const User& right ) { return left.lastConnection() > right.lastConnection(); } );

  QVariantList rows;
  for( const User& user : std::as_const( candidates ) )
  {
    const QDateTime& avatar_last_modified = user.avatar().lastModified();
    rows.append( QVariantMap {
      { QStringLiteral( "userId" ), QVariant::fromValue( user.id() ) },
      { QStringLiteral( "displayName" ), displayNameOf( user ) },
      { QStringLiteral( "colorHex" ), user.profile().color() },
      { QStringLiteral( "avatarVersion" ), avatar_last_modified.isValid() ? avatar_last_modified.toMSecsSinceEpoch() : qint64( 0 ) },
      { QStringLiteral( "lastConnection" ), user.lastConnection().isValid() ? QVariant( user.lastConnection() ) : QVariant() } } );
  }
  return rows;
}

void UserListModel::refreshRelationships()
{
  if( m_userIds.isEmpty() )
    return;

  emit dataChanged( index( 0 ), index( static_cast<int>( m_userIds.size() ) - 1 ), { IsContactRole, IsEffectiveContactRole, ContactSuspendedRole, IsAddableToGroupRole,
                                                                                    IsInvitableAsNewContactRole, IsGroupCandidateRole } );
}

void UserListModel::refreshLegacy()
{
  if( m_userIds.isEmpty() )
    return;

  emit dataChanged( index( 0 ), index( static_cast<int>( m_userIds.size() ) - 1 ), { IsLegacyRole, IsAddableToGroupRole, IsInvitableAsNewContactRole, IsGroupCandidateRole } );
}

void UserListModel::refreshNearby( const QUuid& uuid, VNumber user_id )
{
  Q_UNUSED( uuid )
  const int row = rowForUser( user_id );
  if( row >= 0 )
    emit dataChanged( index( row ), index( row ), { IsNearbyRole } );
  emit nearbyCountChanged();
}

void UserListModel::refreshTransport( VNumber user_id )
{
  const int row = rowForUser( user_id );
  if( row >= 0 )
    emit dataChanged( index( row ), index( row ), { IsOverBluetoothRole } );
}

void UserListModel::refreshDefaultChatReach()
{
  const VNumberSet reach = users().defaultChatReachableUsers();
  VNumberSet changed;
  for( VNumber user_id : reach )
  {
    if( !m_defaultChatReach.contains( user_id ) )
      changed.add( user_id );
  }
  for( VNumber user_id : std::as_const( m_defaultChatReach ) )
  {
    if( !reach.contains( user_id ) )
      changed.add( user_id );
  }
  m_defaultChatReach = reach;

  for( VNumber user_id : changed )
  {
    const int row = rowForUser( user_id );
    if( row >= 0 )
      emit dataChanged( index( row ), index( row ), { InDefaultChatReachRole } );
  }
}

void UserListModel::refreshUser( VNumber user_id )
{
  const bool rows_changed = patchUser( user_id, Repaint::EveryRole );
  emit onlineCountChanged();
  if( rows_changed )
    emit countChanged();
}

bool UserListModel::patchUser( VNumber user_id, Repaint repaint )
{
  const CoreStateUsers& users = this->users();
  const User user = users.findUser( user_id );
  if( !user.isValid() )
    return false;

  const int row = rowForUser( user_id );
  if( user.isHidden() )
    return takeUserRow( user_id ); // the inactive-user sweep hid them: back when they are
  if( row < 0 && users.facts( user_id ).hiddenUntilJudged )
    return false; // never seen before, not judged in sight yet: no row until it arrives (userConnected())
  if( row >= 0 )
  {
    const QModelIndex model_index = index( row );
    const QList<int> roles = repaint == Repaint::EveryRole ? mp_shownRows->roles() : mp_shownRows->changedRoles( row );
    if( !roles.isEmpty() )
      emit dataChanged( model_index, model_index, roles );
    return false;
  }

  beginInsertRows( QModelIndex(), m_userIds.size(), m_userIds.size() );
  m_userIds.append( user_id );
  endInsertRows();
  return true;
}

void UserListModel::removeUserRow( VNumber user_id )
{
  if( !takeUserRow( user_id ) )
    return;
  emit onlineCountChanged();
  emit countChanged();
}

bool UserListModel::takeUserRow( VNumber user_id )
{
  const int row = rowForUser( user_id );
  if( row < 0 )
    return false;

  beginRemoveRows( QModelIndex(), row, row );
  m_userIds.removeAt( row );
  endRemoveRows();
  return true;
}

int UserListModel::count() const noexcept
{
  return static_cast<int>( m_userIds.size() );
}

int UserListModel::rowForUser( VNumber user_id ) const
{
  return m_userIds.indexOf( user_id );
}

void UserListModel::reload()
{
  beginResetModel();

  m_userIds.clear();
  const CoreStateUsers& users = this->users();
  for( const User& user : users.remoteUsers() )
  {
    if( !user.isHidden() && !users.facts( user.id() ).hiddenUntilJudged )
      m_userIds.append( user.id() );
  }

  endResetModel();

  emit onlineCountChanged();
  emit countChanged();
}

const CoreStateUsers& UserListModel::users() const
{
  return m_client.state().users();
}
