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

// Core's lease table: what an accepted Announce or Bye does, the claims of
// the links, and their expiry.

#include "Core.h"
#include "Ed25519Utils.h"
#include "Log.h"
#include "LogText.h"
#include "UserPreferencesPayload.h"

#include <QScopedValueRollback>
#include <QSet>

#include <algorithm>
#include <utility>

namespace
{

/** The kinds requestAnnouncedChanges() notes per user, as bit flags. */
constexpr quint8 c_announcedProfile = 0x01;
constexpr quint8 c_announcedAvatar = 0x02;

} // anonymous namespace

void Core::onAnnounceHeard( const HeardAnnounce& heard )
{
  const AnnouncePayload& announce = heard.announce;
  const User user = m_userManager.findUserByUuid( announce.uuid() );
  if( user.isValid() && user.isLocal() )
    return;

  // The pin first (key continuity): the network thread verified the signature
  // under the key the Announce carries, which anyone can make for any uuid.
  // Only an Announce whose keys are one identity's (the E2E key the signing
  // key's conversion) and the pinned ones is this user's.
  const QByteArray& pinned_e2e_key = user.e2ePublicKey();
  const QByteArray& pinned_signing_key = user.signingPublicKey();
  // Two causes, said apart: a pair that is no identity's (an older build's
  // keys, a forgery) is not a pin overridden, and a log that says "pinned"
  // for a user never seen sends the reader after a pin that does not exist.
  if( !Ed25519Utils::isIdentityPair( announce.e2ePublicKey(), announce.signingPublicKey() ) )
  {
    m_networkStats.noteAnnounceKeyMismatch();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discards an Announce of" << qPrintable( announce.uuid().toString( QUuid::WithoutBraces ) )
                       << "from" << qPrintable( heard.address.toString() ) << "whose two keys are not one identity's -- an older build's, or forged";
    return;
  }
  if( ( !pinned_e2e_key.isEmpty() && pinned_e2e_key != announce.e2ePublicKey() )
      || ( !pinned_signing_key.isEmpty() && pinned_signing_key != announce.signingPublicKey() ) )
  {
    m_networkStats.noteAnnounceKeyMismatch();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discards an Announce of" << qPrintable( announce.uuid().toString( QUuid::WithoutBraces ) )
                       << "from" << qPrintable( heard.address.toString() ) << "carrying a key other than the pinned one";
    return;
  }

  // The floor kept in the row, before sight: the network thread forgets a
  // counter fifteen minutes after its last claim, and this side at a
  // restart, so an Announce a pinned peer once sent would be fresh again --
  // a false presence, or, from a time it was out of our sight, its links
  // closed. Not while an authenticated link opened it (onPeerLinkUp()).
  const bool keys_pinned = !pinned_e2e_key.isEmpty() && !pinned_signing_key.isEmpty();
  if( keys_pinned && announce.counter() <= user.announceCounterFloor() && !m_announceFloorOpen.contains( announce.uuid() ) )
  {
    m_networkStats.noteAnnounceStale();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignores an Announce of user id" << user.id() << "from" << qPrintable( heard.address.toString() )
                       << "at or below the counter kept for it -- a replay";
    return;
  }
  // A new start of the peer (its counter's high half moved), or the first
  // Announce after the floor was opened, is kept: rare enough for a row
  // write, and an Announce accepted is one a replay may not repeat.
  const auto keep_floor = [ this, &user, &announce, keys_pinned ]()
  {
    if( keys_pinned && ( m_announceFloorOpen.contains( announce.uuid() ) || ( announce.counter() >> 32 ) != ( user.announceCounterFloor() >> 32 ) ) )
      raiseAnnounceCounterFloor( announce.uuid(), announce.counter() );
  };

  const bool is_known = user.isValid();
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const CircleSight::Facts declared{ announce.circles(), announce.nodeClass() };
  const qint64 declared_until_msecs = ReachabilityLeaseTable::broadcastExpiryMsecs( heard, m_announceConfig, now_msecs );
  // **Circles count only where the rule says** (a Private network, a VPN):
  // heard anywhere else, neither side has circles -- in sight, and nothing
  // noted among the circles heard on this network.
  const bool circles_count = m_circleNetworkRule.countsOnInterface( heard.interfaceIndex );

  // Sight next: out of it, the two installations do not exist for each
  // other -- no claim, so nothing counts it, asks a route for it or shows
  // it heard, and what its pair claimed ends as at its Bye. What it
  // declared is still worth keeping: the circles on this network, and the
  // dials asked for by anything but this Announce.
  if( circles_count && !CircleSight::inSight( localSightFacts(), declared ) )
  {
    const bool was_known_out_of_sight = isKnownOutOfSight( announce.uuid() );
    bool lease_gone = false;
    if( m_leases.noteOutOfSight( announce, &lease_gone ) == ReachabilityLeaseTable::Noted::Stale )
    {
      m_networkStats.noteAnnounceStale();
      return;
    }
    keep_floor();
    m_circlesHeard.note( announce.uuid(), declared, announce.e2ePublicKey(), declared_until_msecs, ++m_sightDeclarationsArrived );
    m_networkStats.noteAnnounceOutOfSight();
    // A flip only when the verdict changed: it may have been out already.
    const bool flipped_out = is_known && !was_known_out_of_sight && isKnownOutOfSight( announce.uuid() );
    if( flipped_out )
      emit userSightChanged( user.id() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "hears" << qPrintable( announce.uuid().toString( QUuid::WithoutBraces ) )
                       << "from" << qPrintable( heard.address.toString() ) << "out of sight of our circles -- no claim";
    if( !isHeardFirstHand( announce.uuid() ) )
      m_heardUnreached.forget( announce.uuid() );
    if( is_known )
      refreshHeardInBroadcast( user );
    if( lease_gone )
      noteLeasesGone( { announce.uuid() } );
    // Its links too, if it has any: it changed its circles, or we judged a
    // link of it before its Announce said this -- this word is the latest.
    if( is_known && ( isLinkedPeer( user.id() ) || m_pendingSight.isWaiting( user.id() ) ) )
      closeLinksForSight( user.id(), LinkByeReason::OutOfSight );
    // A member we knew nothing of may have been written to in a group.
    if( flipped_out )
      withdrawGroupCopiesOutOfSight();
    return;
  }

  const QDateTime previous_profile_version = m_leases.announcedProfileVersion( announce.uuid() );
  const QDateTime previous_avatar_version = m_leases.announcedAvatarVersion( announce.uuid() );
  if( m_leases.noteAnnounce( heard, is_known, keys_pinned, m_announceConfig, now_msecs ) == ReachabilityLeaseTable::Noted::Stale )
  {
    m_networkStats.noteAnnounceStale();
    return;
  }
  keep_floor();
  // In sight now: a flip only if it was out of sight -- most Announces repeat the last one.
  const bool was_out_of_sight = is_known && isUserKnownOutOfSight( user.id() );
  if( circles_count )
    m_circlesHeard.note( announce.uuid(), declared, announce.e2ePublicKey(), declared_until_msecs, ++m_sightDeclarationsArrived );
  if( was_out_of_sight && !isUserKnownOutOfSight( user.id() ) )
    emit userSightChanged( user.id() );
  // Its own start's attempt: SmartHeardUnreached's entry, reset by a new one.
  m_heardUnreached.noteHeard( announce.uuid(), static_cast<quint32>( announce.counter() >> 32 ), now_msecs );
  if( is_known )
    refreshHeardInBroadcast( user );
  if( keys_pinned && m_peerLinks.hasLinks( user.id() ) )
    requestAnnouncedChanges( user, announce, previous_profile_version, previous_avatar_version );
  if( is_known )
    askLinkForTransfersPausedByItsLoss( user, heard.address );

  // A colleague whose keys we pinned, heard first-hand --
  // promoteToContactOnPrivateNetwork()'s own network test is what
  // "first-hand" means (a source inside a joined private network). An
  // unknown peer is promoted by the dial that follows. Only a peer not a
  // Contact yet: re-tagging a Contact with the network it is heard on now
  // is the connection's job -- every renewal of a peer on two private
  // networks would otherwise rewrite its row. **Never on keys only
  // introduced**: an admin's word is not our handshake, and the dial that
  // follows promotes her.
  if( keys_pinned && user.introducedBy().isNull() && user.relationship() != User::Contact )
    promoteToContactOnPrivateNetwork( user.id(), heard.address.hostAddress() );
}

void Core::requestAnnouncedChanges( const User& user, const AnnouncePayload& announce, const QDateTime& previous_profile_version,
                                    const QDateTime& previous_avatar_version )
{
  // Noted here, asked at least one whole tick later (askAnnouncedChanges()):
  // the peer's own push of the change (CoreUser's loops) left with this
  // Announce and usually lands first -- asking at once would cost every
  // linked peer one more request and answer per change.
  const QDateTime& profile_version = announce.profileVersion();
  if( profile_version.isValid() && profile_version != previous_profile_version && profile_version > user.profile().lastModified() )
    m_announcedChangesNoted[ user.id() ] |= c_announcedProfile;

  const QDateTime& avatar_version = announce.avatarVersion();
  if( avatar_version.isValid() && avatar_version != previous_avatar_version && avatar_version > user.avatar().lastModified() )
    m_announcedChangesNoted[ user.id() ] |= c_announcedAvatar;
}

void Core::askAnnouncedChanges()
{
  // Two generations: what was noted during the previous tick is due now, so
  // a note taken a millisecond before a tick still waits a whole one.
  const QHash<VNumber, quint8> due = std::exchange( m_announcedChangesDue, std::exchange( m_announcedChangesNoted, {} ) );
  for( auto it = due.cbegin(); it != due.cend(); ++it )
  {
    const User user = m_userManager.findUser( it.key() );
    if( !user.isValid() || !m_peerLinks.hasLinks( user.id() ) )
      continue;

    const auto still_newer = [ this, &user ]( quint8 kind )
    {
      return kind == c_announcedProfile ? m_leases.announcedProfileVersion( user.privateUuid() ) > user.profile().lastModified()
                                        : m_leases.announcedAvatarVersion( user.privateUuid() ) > user.avatar().lastModified();
    };
    for( const quint8 kind : { c_announcedProfile, c_announcedAvatar } )
    {
      if( ( it.value() & kind ) == 0 || !still_newer( kind ) )
        continue; // not announced, or the push already brought it
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user.id() << "announced a newer" << ( kind == c_announcedProfile ? "profile" : "avatar" ) << "-- asking for it";
      m_networkStats.noteAnnouncedVersionRequest();
      if( kind == c_announcedProfile )
      {
        postIdentityRequest( user );
        postProfileRequest( user );
      }
      else
        postAvatarRequest( user );
    }
  }
}

void Core::onByeHeard( const QUuid& uuid, quint64 counter, const QByteArray& signing_key )
{
  const User user = m_userManager.findUserByUuid( uuid );
  if( user.isValid() && user.isLocal() )
    return;

  // The network thread verified it under some key heard for that uuid;
  // only the pinned one may withdraw the claims, or, with none pinned, the
  // one whose conversion is the pinned E2E key -- the arithmetic proves
  // it the owner's -- or, with nothing pinned, a key whose Announces we
  // accepted.
  const QByteArray& pinned_signing_key = user.signingPublicKey();
  const QByteArray& pinned_e2e_key = user.e2ePublicKey();
  const bool accepted = !pinned_signing_key.isEmpty() ? signing_key == pinned_signing_key
                        : !pinned_e2e_key.isEmpty()   ? Ed25519Utils::isIdentityPair( pinned_e2e_key, signing_key )
                                                      : m_leases.hasPair( uuid, signing_key );
  if( !accepted )
  {
    m_networkStats.noteByeIgnoredOtherKey();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignores a Bye of" << qPrintable( uuid.toString( QUuid::WithoutBraces ) ) << "signed by a key other than the pinned one";
    return;
  }

  // A Bye at or below the floor kept is an old one replayed: the claims it would end are a live session's.
  if( !pinned_signing_key.isEmpty() && counter <= user.announceCounterFloor() && !m_announceFloorOpen.contains( uuid ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignores a Bye of user id" << user.id() << "at or below the counter kept for it -- a replay";
    return;
  }

  const bool lease_gone = m_leases.noteBye( uuid, signing_key, counter );
  raiseAnnounceCounterFloor( uuid, counter ); // nothing of that session can be replayed after it
  const bool was_out_of_sight = user.isValid() && isUserKnownOutOfSight( user.id() );
  m_circlesHeard.forget( uuid ); // gone from this network: its circles with it
  if( user.isValid() && isUserKnownOutOfSight( user.id() ) != was_out_of_sight )
    emit userSightChanged( user.id() );
  if( !isHeardFirstHand( uuid ) )
    m_heardUnreached.forget( uuid );
  const VNumber user_id = user.isValid() ? user.id() : ID_INVALID;
  emit byeReceived( uuid, user_id );
  if( user.isValid() )
    refreshHeardInBroadcast( user );
  if( lease_gone )
    noteLeasesGone( { uuid } );
}

void Core::onAddressClaimVoided( const NetworkAddress& network_address )
{
  noteLeasesDropped( m_leases.voidAddress( network_address ), false );
}

void Core::onDialEndedWithoutHandshake( const NetworkAddress& network_address )
{
  for( const QUuid& uuid : m_leases.uuidsHeardAt( network_address ) )
    m_heardUnreached.noteDialEnded( uuid );

  // A LAN endpoint a Bluetooth peer sent: isolation, remembered until the retry time.
  const QList<VNumber> lan_peers = m_lanFromBluetooth.noteDialFailed( network_address.hostAddress(), network_address.hostPort(), m_monotonicClock.elapsed() );
  for( VNumber user_id : lan_peers )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the LAN endpoint" << qPrintable( network_address.toString() ) << "user id" << user_id
                       << "sent over Bluetooth was not reached -- not dialed again for" << m_meshConfig.lanFromBluetoothRetrySecs << "s";
    emit lanFromBluetoothReported( user_id, network_address, LanFromBluetoothOutcome::Unreachable );
  }
}

void Core::onDialFailedOnTheWire( const NetworkAddress& network_address, const QString& outcome )
{
  for( const QUuid& uuid : m_leases.uuidsHeardAt( network_address ) )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    if( m_unreachableWarned.contains( uuid ) || ( user.isValid() && m_networkReachableUsers.contains( user.id() ) ) )
      continue;
    m_unreachableWarned.insert( uuid );
    const QString name = user.isValid() && !user.profile().displayName().isEmpty() ? user.profile().displayName() : uuid.toString( QUuid::WithoutBraces );
    // While our own reach is refused (macOS's Local Network), the other PC is not the cause.
    const QString cause = m_localNetworkUnreachable ? QStringLiteral( "this computer's own reach of the local network is refused (on macOS the Local Network permission)" )
                                                    : QStringLiteral( "a firewall on that PC, or a network keeping devices apart" );
    qCWarning( lcCore ) << qPrintable( objectName() ) << "heard" << qPrintable( LogText::quoted( name ) ) << "at" << qPrintable( network_address.toString() )
                        << qPrintable( QStringLiteral( "but cannot connect (%1): %2" ).arg( outcome, cause ) );
  }
}

void Core::askAboutHeardUnreached( qint64 now_msecs )
{
  if( m_heardUnreached.size() == 0 || m_networkReachableUsers.isEmpty() || hasOutstandingPeerListRequest( now_msecs ) )
    return;

  const QList<QUuid> due = m_heardUnreached.due( now_msecs, m_gossipConfig.unreachedHeardGraceMsecs,
                                                 [ this ]( const QUuid& uuid ) { return isUnreached( uuid ); } );
  if( due.isEmpty() )
    return;

  // One a tick: the list it brings usually answers the other due ones too.
  const QUuid& uuid = due.first();
  const User user = m_userManager.findUserByUuid( uuid );
  // The claim that counts, as isHeardFirstHand() says: the pinned key's
  // when one is pinned, so a forged Announce of the same uuid from another
  // interface cannot choose whom we ask.
  int subject_interface = 0;
  if( user.isValid() && !user.signingPublicKey().isEmpty() )
  {
    if( const std::optional<LeaseClaim> claim = m_leases.broadcastClaimUnder( uuid, user.signingPublicKey() ); claim.has_value() )
      subject_interface = claim->interfaceIndex;
  }
  else
  {
    for( const LeaseClaim& claim : m_leases.claims( uuid ) )
    {
      if( claim.source == LeaseClaim::Source::Broadcast )
      {
        subject_interface = claim.interfaceIndex;
        break;
      }
    }
  }

  QList<SmartHeardUnreached::Target> targets;
  for( VNumber peer_id : std::as_const( m_networkReachableUsers ) )
  {
    // Only a peer whose list can bring a route: one that relays (its
    // entries become candidates only then, onGossipMessageReceived()).
    if( !mayAskForPeerList( peer_id, now_msecs ) || !isRelayingHop( m_userManager.findUser( peer_id ) ) )
      continue;

    SmartHeardUnreached::Target target;
    target.peerId = peer_id;
    target.heardOnSameInterface = subject_interface != 0 && heardInterfacesOf( peer_id ).contains( subject_interface );
    const auto remembered = m_rememberedPeerLists.constFind( peer_id );
    if( remembered != m_rememberedPeerLists.constEnd() )
      target.lastListAtMsecs = remembered->receivedAtMsecs;
    targets.append( target );
  }

  const VNumber peer_id = SmartHeardUnreached::pickTarget( targets );
  if( peer_id == ID_INVALID )
    return; // every peer just answered or is being asked: still due on a later tick

  m_heardUnreached.noteAsked( uuid );
  postPeerListRequest( peer_id, now_msecs );
  m_networkStats.notePeerListRequestForUnreached();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "hears" << qPrintable( uuid.toString( QUuid::WithoutBraces ) ) << "(user id"
                     << ( user.isValid() ? user.id() : ID_INVALID ) << ") but reaches it by no link and no route -- asking user id" << peer_id << "for its peer list";
}

QSet<int> Core::heardInterfacesOf( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.signingPublicKey().isEmpty() )
    return {};

  const std::optional<LeaseClaim> claim = m_leases.broadcastClaimUnder( user.privateUuid(), user.signingPublicKey() );
  return claim.has_value() ? QSet<int>{ claim->interfaceIndex } : QSet<int>{};
}

bool Core::isHeardFirstHand( const QUuid& uuid ) const
{
  const User user = m_userManager.findUserByUuid( uuid );
  if( user.isValid() && !user.signingPublicKey().isEmpty() )
    return m_leases.hasBroadcastClaimUnder( uuid, user.signingPublicKey() );
  return m_leases.hasBroadcastClaim( uuid );
}

CircleSight::Facts Core::localSightFacts() const
{
  return CircleSight::Facts{ circles(), m_localNodeClass };
}

std::optional<CircleSight::Facts> Core::lastDeclaredSightFacts( const QUuid& uuid ) const
{
  return declaredSightFacts( m_userManager.findUserByUuid( uuid ), uuid );
}

std::optional<CircleSight::Facts> Core::declaredSightFacts( const User& user, const QUuid& uuid ) const
{
  const std::optional<CircleSight::Facts> on_link = linkDeclaredSightFacts( user );
  const std::optional<CircleSight::Facts> heard = m_circlesHeard.factsOf( uuid, user.e2ePublicKey() ); // an invalid row pins nothing
  if( !on_link.has_value() || !heard.has_value() )
    return on_link.has_value() ? on_link : heard;
  return m_circlesDeclaredOnLink.value( user.id() ) >= m_circlesHeard.notedAtOf( uuid, user.e2ePublicKey() ).value_or( 0 ) ? on_link : heard;
}

std::optional<CircleSight::Facts> Core::linkDeclaredSightFacts( const User& user ) const
{
  // What a link still up brought: its UserPreferences reach every link
  // the moment it is ready. **Never what a link that is gone brought**:
  // saved with the row and shown, but the peer may have changed them
  // while away. A row never linked holds the defaults, no declaration.
  if( !user.isValid() || user.isLocal() || !m_circlesDeclaredOnLink.contains( user.id() ) )
    return std::nullopt;
  return CircleSight::Facts{ user.preferences().circles(), user.preferences().nodeClass() };
}

bool Core::isKnownOutOfSight( const QUuid& uuid ) const
{
  const std::optional<CircleSight::Facts> declared = lastDeclaredSightFacts( uuid );
  return declared.has_value() && !CircleSight::inSight( localSightFacts(), *declared );
}

bool Core::isUserKnownOutOfSight( VNumber user_id ) const
{
  if( user_id == ID_LOCAL_USER )
    return false;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return false;
  // As isKnownOutOfSight(), from the row in hand: no search by uuid, which
  // would make a pass over every user quadratic.
  const std::optional<CircleSight::Facts> declared = declaredSightFacts( user, user.privateUuid() );
  return declared.has_value() && !CircleSight::inSight( localSightFacts(), *declared );
}

QList<std::pair<VNumber, VNumber>> Core::groupMembersOutOfSightOfEachOther( VNumber group_id ) const
{
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return {};

  // Each member's values looked up once: a group of 300 is 45000 pairs.
  QList<std::pair<VNumber, CircleSight::Facts>> declared;
  for( VNumber member_id : group.usersId() )
  {
    if( member_id == ID_LOCAL_USER )
      continue;
    if( std::optional<CircleSight::Facts> facts = lastDeclaredSightFacts( m_userManager.findUser( member_id ).privateUuid() ); facts.has_value() )
      declared.append( { member_id, *facts } );
  }
  std::ranges::sort( declared, {}, &std::pair<VNumber, CircleSight::Facts>::first );

  QList<std::pair<VNumber, VNumber>> pairs;
  for( qsizetype i = 0; i < declared.size(); ++i )
  {
    for( qsizetype j = i + 1; j < declared.size(); ++j )
    {
      if( !CircleSight::inSight( declared.at( i ).second, declared.at( j ).second ) )
        pairs.append( { declared.at( i ).first, declared.at( j ).first } );
    }
  }
  return pairs;
}

bool Core::areKnownOutOfSight( const QUuid& one, const QUuid& other ) const
{
  const std::optional<CircleSight::Facts> one_declared = lastDeclaredSightFacts( one );
  if( !one_declared.has_value() )
    return false;
  const std::optional<CircleSight::Facts> other_declared = lastDeclaredSightFacts( other );
  return other_declared.has_value() && !CircleSight::inSight( *one_declared, *other_declared );
}

void Core::setHoldsPeersUntilJudged( bool holds ) noexcept
{
  m_holdsPeersUntilJudged = holds;
}

bool Core::isLinkedPeer( VNumber user_id ) const noexcept
{
  return m_networkReachableUsers.contains( user_id ) || m_bluetoothReachableUsers.contains( user_id );
}

void Core::awaitSight( VNumber user_id )
{
  const std::optional<PendingSightTable::Entry> entry = m_pendingSight.entry( user_id );
  if( !entry.has_value() )
    return;

  if( entry->state == PendingSightTable::State::Refused )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "closes a new link of user id" << user_id << "as its others --" << linkByeReasonName( entry->refusal );
    emit closePeerLinksRequested( user_id, entry->refusal );
    return;
  }

  // Ours first, on this link, so that the peer can judge us as we judge
  // it: the outbox waits for a peer Online, and this one is not yet.
  if( m_pendingSight.takePreferencesToSend( user_id ) )
    offerPreferences( user_id ); // its digest of ours decides whether they go whole

  // Its Announce, if one was heard, judges it now; else its preferences
  // will. **Only one heard under the key its handshake just pinned**: an
  // Announce anyone forged for a uuid never met, under a pair of its own,
  // would otherwise close that installation's first link for good.
  const User user = m_userManager.findUser( user_id );
  const std::optional<CircleSight::Facts> heard = m_circlesHeard.factsOf( user.privateUuid(), user.e2ePublicKey() );
  if( !heard.has_value() )
    return;
  if( CircleSight::inSight( localSightFacts(), *heard ) )
    admitPeer( user_id );
  else
    closeLinksForSight( user_id, LinkByeReason::OutOfSight );
}

void Core::admitPeer( VNumber user_id )
{
  const std::optional<PendingSightTable::Entry> entry = m_pendingSight.take( user_id );
  if( !entry.has_value() )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "admits user id" << user_id << "-- in sight of our circles," << entry->held.size()
                     << "message(s) held for it";
  if( entry->network.has_value() )
    runPeerConnected( user_id, *entry->network, entry->preferencesSent );
  if( entry->bluetooth )
    runBluetoothPeerConnected( user_id, entry->preferencesSent );
  // Each as it came: a relayed one keeps what the choke point reads of it
  // (a peer list relayed is refused, an answer in clear is not taken).
  for( const PendingSightTable::HeldMessage& held : entry->held )
  {
    const QScopedValueRollback<bool> relayed( m_deliveringRelayedMessage, held.relayed );
    const QScopedValueRollback<bool> plaintext( m_deliveringPlaintextRelay, held.plaintextRelay );
    onMessageReceived( user_id, held.message );
  }
}

void Core::closeLinksForSight( VNumber user_id, LinkByeReason reason )
{
  if( m_pendingSight.isRefused( user_id ) || m_linksClosingForSight.contains( user_id ) )
    return; // closing already: every Announce of it would ask again

  if( m_pendingSight.contains( user_id ) )
    m_pendingSight.refuse( user_id, reason, m_monotonicClock.elapsed() + m_keepaliveConfig.circlesHoldWaitMsecs );
  else
    m_linksClosingForSight.insert( user_id );

  if( reason == LinkByeReason::OutOfSight )
    m_networkStats.notePeerClosedOutOfSight();
  else
    m_networkStats.notePeerClosedSightNotDeclared();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "closes every link to user id" << user_id << "--" << linkByeReasonName( reason );
  emit closePeerLinksRequested( user_id, reason );
}

void Core::holdForSight( VNumber user_id, const Message& message )
{
  const qint64 message_bytes = message.toByteArray().size();
  const auto overflow = [ this ]( VNumber closed_id )
  {
    m_networkStats.noteCirclesHoldOverflow();
    closeLinksForSight( closed_id, LinkByeReason::SightNotDeclared );
  };

  const qint64 total_max = m_keepaliveConfig.circlesHoldBytesTotal;
  while( m_pendingSight.heldBytes() + message_bytes > total_max )
  {
    const VNumber largest = m_pendingSight.largestHolder();
    const qint64 sender_would_hold = m_pendingSight.heldBytesOf( user_id ) + message_bytes;
    const std::optional<PendingSightTable::Entry> largest_entry = m_pendingSight.entry( largest );
    const std::optional<PendingSightTable::Entry> sender_entry = m_pendingSight.entry( user_id );
    const bool sender_pays = !largest_entry.has_value() || largest == user_id || sender_would_hold > largest_entry->heldBytes
                             || ( sender_would_hold == largest_entry->heldBytes && sender_entry.has_value()
                                  && sender_entry->openedOrder < largest_entry->openedOrder );
    if( sender_pays )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "would hold the most of the" << total_max
                          << "bytes every peer may send before declaring its circles -- closing it";
      overflow( user_id );
      return;
    }
    qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << largest << "holds the most (" << largest_entry->heldBytes << "bytes) of the"
                        << total_max << "every peer may send before declaring its circles -- closing it to make room";
    overflow( largest );
    if( m_pendingSight.heldBytesOf( largest ) > 0 )
    {
      overflow( user_id ); // never expected: a close that freed nothing would loop for ever
      return;
    }
  }

  switch( m_pendingSight.hold( user_id, message, message_bytes, m_keepaliveConfig.circlesHoldBytesPerPeer, m_deliveringRelayedMessage, m_deliveringPlaintextRelay ) )
  {
    case PendingSightTable::Hold::Held:
      return;
    case PendingSightTable::Hold::Full:
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "sent more than" << PendingSightTable::c_maxHeldMessages
                          << "messages before declaring its circles";
      break;
    case PendingSightTable::Hold::TooManyBytes:
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "sent more than" << m_keepaliveConfig.circlesHoldBytesPerPeer
                          << "bytes before declaring its circles";
      break;
  }
  overflow( user_id );
}

void Core::forgetUnjudgedPeer( VNumber user_id, const PendingSightTable::Entry& entry )
{
  m_circlesDeclaredOnLink.remove( user_id );
  m_peerPreferencesOnTheirWay.remove( user_id );
  if( !entry.minted )
    return; // known before: its row stays as it was, offline

  // **Not a row something else names since**: a group snapshot taken
  // during the hold may list it; its row stays, as the inactive sweep
  // keeps one with traces.
  const User user = m_userManager.findUser( user_id );
  if( user.isValid() && !hasTraces( user ) && eraseUserRow( user ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "forgets user id" << user_id << "-- never in sight, its row made by its link alone";
}

void Core::expirePendingSight()
{
  for( VNumber user_id : m_pendingSight.due( m_monotonicClock.elapsed() ) )
  {
    const std::optional<PendingSightTable::Entry> entry = m_pendingSight.entry( user_id );
    if( !entry.has_value() )
      continue;

    if( entry->state == PendingSightTable::State::Waiting && ( entry->network.has_value() || entry->bluetooth ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "declared no circles in" << m_keepaliveConfig.circlesHoldWaitMsecs << "ms";
      closeLinksForSight( user_id, LinkByeReason::SightNotDeclared );
      continue;
    }

    // No link of it ever came up, or its links outlived the refusal.
    if( const std::optional<PendingSightTable::Entry> taken = m_pendingSight.take( user_id ); taken.has_value() )
      forgetUnjudgedPeer( user_id, *taken );
  }
}

void Core::takeCircleNetworkRule()
{
  m_circleNetworkRule = m_networkClassifier.circleNetworkRule();
  m_circleNetworkRule.setCountsOnEveryNetwork( circlesOnEveryNetwork() );
  emit circleNetworkRuleChanged( m_circleNetworkRule );
}

void Core::followCircleNetworkRule()
{
  QSet<VNumber> counted_before;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online && circlesCountWith( user.id() ) )
      counted_before.insert( user.id() );
  }

  takeCircleNetworkRule();

  int turned = 0;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() != User::Online || circlesCountWith( user.id() ) == counted_before.contains( user.id() ) )
      continue;
    // Each its own: our circles only where they now count with it.
    post( user.id(), Message( Message::Type::UserPreferences, localPreferencesFor( user.id() ) ), SmartOutbox::Kind::FanOut );
    ++turned;
  }
  if( turned == 0 )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "circles now count otherwise with" << turned << "online peer(s) -- our preferences sent to each again";
  circlesSightChanged();
}

void Core::judgeSightAgain()
{
  const CircleSight::Facts mine = localSightFacts();

  // Claims: whoever last announced circles now out of ours.
  QSet<QUuid> out_of_sight;
  for( const QUuid& uuid : m_circlesHeard.uuids() )
  {
    const std::optional<CircleSight::Facts> declared = lastDeclaredSightFacts( uuid ); // its link's word, when one declared
    if( declared.has_value() && !CircleSight::inSight( mine, *declared ) )
      out_of_sight.insert( uuid );
  }
  if( !out_of_sight.isEmpty() )
  {
    noteLeasesDropped( m_leases.endBroadcastClaimsOf( out_of_sight ), false );
    for( const QUuid& uuid : std::as_const( out_of_sight ) )
    {
      if( !isHeardFirstHand( uuid ) )
        m_heardUnreached.forget( uuid );
    }
  }

  // Links: a peer whose fresh values are now out of sight.
  const QSet<VNumber> linked = m_networkReachableUsers | m_bluetoothReachableUsers;
  for( VNumber user_id : linked )
  {
    if( isKnownOutOfSight( m_userManager.findUser( user_id ).privateUuid() ) )
      closeLinksForSight( user_id, LinkByeReason::OutOfSight );
  }

  // Held peers judge us on what we sent them: they get the new ones.
  for( VNumber user_id : m_pendingSight.waiting() )
  {
    if( m_pendingSight.entry( user_id )->preferencesSent )
      sendToReachablePeer( user_id, Message( Message::Type::UserPreferences, localPreferencesFor( user_id ) ) );
  }

  // Group members now out of sight are owed nothing.
  withdrawGroupCopiesOutOfSight();
}

bool Core::isUnreached( const QUuid& uuid ) const
{
  const User user = m_userManager.findUserByUuid( uuid );
  if( !user.isValid() )
    return true; // no row: nothing links or routes to it
  if( user.isLocal() )
    return false;

  const VNumber user_id = user.id();
  return !m_networkReachableUsers.contains( user_id ) && !m_bluetoothReachableUsers.contains( user_id ) && !m_relayRoutingTable.hasCandidates( user.privateUuid() );
}

void Core::syncLeaseLinks( VNumber user_id )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  QList<LeaseClaim> connection_claims;
  for( const PeerLink& link : m_peerLinks.links( user_id ) )
  {
    LeaseClaim claim;
    claim.source = LeaseClaim::Source::Connection;
    claim.address = link.remoteAddress;
    claim.linkId = link.linkId;
    connection_claims.append( claim );
  }
  if( m_leases.setLinks( user.privateUuid(), connection_claims ) )
    noteLeasesGone( { user.privateUuid() } );
  // The user row a dial created after its Announce: heard since before the row existed.
  refreshHeardInBroadcast( user );
}

void Core::expireLeases()
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const CircleSight::Facts mine = localSightFacts();
  for( const CirclesHeard::Expired& expired : m_circlesHeard.expire( now_msecs ) )
  {
    // What it had announced decided its verdict until now, unless its link declared later: then the link still does.
    const User user = m_userManager.findUserByUuid( expired.uuid );
    const bool link_decided = user.isValid() && linkDeclaredSightFacts( user ).has_value() && m_circlesDeclaredOnLink.value( user.id() ) >= expired.notedAt;
    const bool decided_nothing = !user.e2ePublicKey().isEmpty() && expired.e2eKey != user.e2ePublicKey(); // heard under another key than the pinned one
    if( user.isValid() && !link_decided && !decided_nothing && isUserKnownOutOfSight( user.id() ) != !CircleSight::inSight( mine, expired.facts ) )
      emit userSightChanged( user.id() );
  }
  noteLeasesDropped( m_leases.expire( now_msecs ), true );
}

void Core::keepLeaseInterfaces( const QList<JoinedNetwork>& joined_networks )
{
  QSet<int> live_interface_indexes;
  for( const JoinedNetwork& network : joined_networks )
    live_interface_indexes.insert( network.interfaceIndex );
  noteLeasesDropped( m_leases.keepInterfaces( live_interface_indexes ), false );
}

void Core::noteLeasesDropped( const ReachabilityLeaseTable::Dropped& dropped, bool is_expiry )
{
  for( const QUuid& uuid : dropped.touched )
  {
    // SmartHeardUnreached's bound: an entry lives only while it is heard.
    if( !isHeardFirstHand( uuid ) )
      m_heardUnreached.forget( uuid );

    const User user = m_userManager.findUserByUuid( uuid );
    if( !user.isValid() || !refreshHeardInBroadcast( user ) )
      continue;

    // The probe on silence: the pin's own claim expired while linked --
    // whether it is still there is for the link to say, now. After the
    // pace is withdrawn, so the link probes at the formula's pace. Only
    // an expiry: a voided address has no live link, a lost interface is
    // our side.
    if( is_expiry && m_peerLinks.hasLinks( user.id() ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user.id() << "no longer heard in broadcast while linked -- asking for a probe";
      emit probeOnSilenceRequested( user.id() );
    }
  }
  noteNearbyLost( dropped.nearbyLost );
  noteMeshLost( dropped.meshLost );
  noteLeasesGone( dropped.gone );
}

bool Core::refreshHeardInBroadcast( const User& user )
{
  if( !user.isValid() || user.isLocal() )
    return false;

  // **Heard means heard under the pinned signing key**: any key can carry
  // a uuid and its public E2E key in an Announce, so a claim of another
  // pair must neither keep the heard pace nor hold back the probe on
  // silence. No signing key pinned: never heard -- the formula's pace, as
  // before the lease existed, the same rule as onByeHeard().
  const QByteArray& pinned_signing_key = user.signingPublicKey();
  const bool is_heard = !pinned_signing_key.isEmpty() && m_leases.hasBroadcastClaimUnder( user.privateUuid(), pinned_signing_key );
  if( is_heard == m_heardInBroadcast.contains( user.id() ) )
    return false;

  if( is_heard )
    m_heardInBroadcast.insert( user.id() );
  else
    m_heardInBroadcast.remove( user.id() );
  emit heardInBroadcastChanged( user.id(), is_heard );
  return !is_heard;
}

void Core::forgetHeardInBroadcast( VNumber user_id )
{
  if( m_heardInBroadcast.remove( user_id ) )
    emit heardInBroadcastChanged( user_id, false );
}

void Core::noteLeasesGone( const QList<QUuid>& uuids )
{
  // **Never a status change**: a connection still means online, so this
  // only says so.
  for( const QUuid& uuid : uuids )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    const VNumber user_id = user.isValid() ? user.id() : ID_INVALID;
    m_networkStats.noteLeaseExpired();
    // Silent here from now on: the last counter accepted is what a replay would have to beat, after a restart too.
    if( const quint64 last_counter = m_leases.lastCounter( uuid ); last_counter > 0 )
      raiseAnnounceCounterFloor( uuid, last_counter );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no claim left for" << qPrintable( uuid.toString( QUuid::WithoutBraces ) ) << "(user id" << user_id << ")";
    emit leaseExpired( uuid, user_id );
  }
}

void Core::raiseAnnounceCounterFloor( const QUuid& uuid, quint64 counter )
{
  User user = m_userManager.findUserByUuid( uuid );
  if( !user.isValid() || user.e2ePublicKey().isEmpty() || user.signingPublicKey().isEmpty() )
    return;
  // **Deliberately lowered only once the floor was opened**: by an
  // authenticated link, which no replay makes. Otherwise it only grows.
  const bool was_open = m_announceFloorOpen.remove( uuid );
  if( counter == user.announceCounterFloor() || ( !was_open && counter < user.announceCounterFloor() ) )
    return;
  user.setAnnounceCounterFloor( counter );
  m_userManager.setUser( user );
  emit userSaveRequested( user.id() );
}
