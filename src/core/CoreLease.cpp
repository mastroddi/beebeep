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
#include "AnnounceBindingPayload.h"
#include "SmartAnnounceIdSchedule.h"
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
  const qint64 now_msecs = m_monotonicClock.elapsed();
  keepIdentityInUseHeardFrom( heard, now_msecs );

  // **Whose it is, only a link can say**: an Announce names nobody. An id no
  // link bound earned its dial on the network thread and nothing more here;
  // it is kept a claim's time, so a link that binds it soon has it at once.
  const QUuid uuid = m_announceBindings.uuidOf( announce.id() );
  if( uuid.isNull() )
  {
    if( m_unboundAnnounces.contains( announce.id() ) || m_unboundAnnounces.size() < c_unboundAnnouncesMax )
      m_unboundAnnounces.insert( announce.id(), UnboundAnnounce{ heard, ReachabilityLeaseTable::broadcastExpiryMsecs( heard, m_announceConfig, now_msecs ) } );
    return;
  }
  m_unboundAnnounces.remove( announce.id() );
  onBoundAnnounceHeard( uuid, heard, now_msecs );
}

void Core::onBoundAnnounceHeard( const QUuid& uuid, const HeardAnnounce& heard, qint64 now_msecs )
{
  const AnnouncePayload& announce = heard.announce;
  const User user = m_userManager.findUserByUuid( uuid );
  if( user.isValid() && user.isLocal() )
    return;

  const bool is_known = user.isValid();
  const qint64 declared_until_msecs = ReachabilityLeaseTable::broadcastExpiryMsecs( heard, m_announceConfig, now_msecs );
  const CirclesHeard::Heard declared{ announce.id(), announce.circleTokens(), announce.isRelay(), ++m_sightDeclarationsArrived };
  // **Circles count only where the rule says** (a Private network, a VPN):
  // heard anywhere else, neither side has circles -- in sight, and nothing
  // noted among the circles heard on this network.
  const bool circles_count = m_circleNetworkRule.countsOnInterface( heard.interfaceIndex );

  // Sight next: out of it, the two installations do not exist for each
  // other -- no claim, so nothing counts it, asks a route for it or shows
  // it heard, and what its id claimed ends as at its Bye. What it
  // declared is still worth keeping: the dials asked for by anything but
  // this Announce.
  if( circles_count && !declared.isInSightOf( localSightFacts() ) )
  {
    const bool was_known_out_of_sight = isKnownOutOfSight( uuid );
    bool lease_gone = false;
    if( m_leases.noteOutOfSight( uuid, announce.id(), announce.counter(), &lease_gone ) == ReachabilityLeaseTable::Noted::Stale )
    {
      m_networkStats.noteAnnounceStale();
      return;
    }
    m_circlesHeard.note( uuid, declared, declared_until_msecs );
    m_networkStats.noteAnnounceOutOfSight();
    // A flip only when the verdict changed: it may have been out already.
    const bool flipped_out = is_known && !was_known_out_of_sight && isKnownOutOfSight( uuid );
    if( flipped_out )
      emit userSightChanged( user.id() );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "hears" << qPrintable( uuid.toString( QUuid::WithoutBraces ) )
                       << "from" << qPrintable( heard.address.toString() ) << "out of sight of our circles -- no claim";
    if( !isHeardFirstHand( uuid ) )
      m_heardUnreached.forget( uuid );
    if( is_known )
      refreshHeardInBroadcast( user );
    if( lease_gone )
      noteLeasesGone( { uuid } );
    // Its links too, if it has any: it changed its circles, or we judged a
    // link of it before its Announce said this -- this word is the latest.
    if( is_known && ( isLinkedPeer( user.id() ) || m_pendingSight.isWaiting( user.id() ) ) )
      closeLinksForSight( user.id(), LinkByeReason::OutOfSight );
    // A member we knew nothing of may have been written to in a group.
    if( flipped_out )
      withdrawGroupCopiesOutOfSight();
    return;
  }

  if( m_leases.noteAnnounce( uuid, heard, is_known, m_announceConfig, now_msecs ) == ReachabilityLeaseTable::Noted::Stale )
  {
    m_networkStats.noteAnnounceStale();
    return;
  }
  // In sight now: a flip only if it was out of sight -- most Announces repeat the last one.
  const bool was_out_of_sight = is_known && isUserKnownOutOfSight( user.id() );
  if( circles_count )
    m_circlesHeard.note( uuid, declared, declared_until_msecs );
  if( was_out_of_sight && !isUserKnownOutOfSight( user.id() ) )
    emit userSightChanged( user.id() );
  // A link of it waiting to be judged: this word admits it, as at its link-up (awaitSight()).
  if( is_known && circles_count && m_pendingSight.isWaiting( user.id() ) )
    admitPeer( user.id() );
  // One attempt per id: a new id is a new start, a new network or a new period.
  m_heardUnreached.noteHeard( uuid, static_cast<quint32>( qHash( announce.id() ) ), now_msecs );
  if( is_known )
  {
    refreshHeardInBroadcast( user );
    askLinkForTransfersPausedByItsLoss( user, heard.address );
  }

  // A colleague whose keys we pinned, heard first-hand -- its id bound by
  // a link, so the Announce is its own as surely as one under its pinned
  // key was. promoteToContactOnPrivateNetwork()'s own network test is what
  // "first-hand" means (a source inside a joined private network). Only a
  // peer not a Contact yet: re-tagging a Contact with the network it is
  // heard on now is the connection's job -- every renewal of a peer on two
  // private networks would otherwise rewrite its row. **Never on keys only
  // introduced**: an admin's word is not our handshake.
  const bool keys_pinned = is_known && !user.e2ePublicKey().isEmpty() && !user.signingPublicKey().isEmpty();
  if( keys_pinned && user.introducedBy().isNull() && user.relationship() != User::Contact )
    promoteToContactOnPrivateNetwork( user.id(), heard.address.hostAddress() );
}

void Core::noteAnnouncedChanges( const User& user, const QDateTime& previous_profile_version, const QDateTime& previous_avatar_version )
{
  // Noted here, asked at least one whole tick later (askAnnouncedChanges()):
  // the peer's own push of the change (CoreUser's loops) left with this
  // binding and usually lands first -- asking at once would cost every
  // linked peer one more request and answer per change. **The link's first
  // binding arrives after our connect-time requests**: what they asked
  // already names the version we hold, and the answer brings the newer one,
  // so it is not asked twice.
  const bool profile_asked = m_profileAskedAtConnect.remove( user.id() );
  const bool avatar_asked = m_avatarAskedAtConnect.remove( user.id() );
  const QDateTime profile_version = m_announceBindings.profileVersion( user.privateUuid() );
  if( !profile_asked && profile_version.isValid() && profile_version != previous_profile_version && profile_version > user.profile().lastModified() )
    m_announcedChangesNoted[ user.id() ] |= c_announcedProfile;

  const QDateTime avatar_version = m_announceBindings.avatarVersion( user.privateUuid() );
  if( !avatar_asked && avatar_version.isValid() && avatar_version != previous_avatar_version && avatar_version > user.avatar().lastModified() )
    m_announcedChangesNoted[ user.id() ] |= c_announcedAvatar;
}

void Core::dropAnnouncedChangesAskedAtConnect( VNumber user_id )
{
  quint8 asked = 0;
  if( m_profileAskedAtConnect.contains( user_id ) )
    asked |= c_announcedProfile;
  if( m_avatarAskedAtConnect.contains( user_id ) )
    asked |= c_announcedAvatar;
  for( QHash<VNumber, quint8>* generation : { &m_announcedChangesNoted, &m_announcedChangesDue } )
  {
    const auto it = generation->find( user_id );
    if( it == generation->end() )
      continue;
    *it &= static_cast<quint8>( ~asked );
    if( *it == 0 )
      generation->erase( it );
  }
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
      return kind == c_announcedProfile ? m_announceBindings.profileVersion( user.privateUuid() ) > user.profile().lastModified()
                                        : m_announceBindings.avatarVersion( user.privateUuid() ) > user.avatar().lastModified();
    };
    for( const quint8 kind : { c_announcedProfile, c_announcedAvatar } )
    {
      if( ( it.value() & kind ) == 0 || !still_newer( kind ) )
        continue; // not told, or the push already brought it
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user.id() << "told a newer" << ( kind == c_announcedProfile ? "profile" : "avatar" ) << "-- asking for it";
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

void Core::onByeHeard( const QByteArray& id, quint64 counter )
{
  m_unboundAnnounces.remove( id );
  // Only a bound id is somebody's departure: an unbound one withdrew a claim nobody named.
  const QUuid uuid = m_announceBindings.uuidOf( id );
  if( uuid.isNull() )
    return;
  const User user = m_userManager.findUserByUuid( uuid );
  if( user.isValid() && user.isLocal() )
    return;

  const bool lease_gone = m_leases.noteBye( uuid, id, counter );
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

void Core::onInboundLinkUp( const QHostAddress& peer_host, const QHostAddress& local_host )
{
  m_firewallWatcher.noteInboundLink( peer_host.toString(), local_host.toString(), static_cast<int>( m_networkClassifier.joinedNetworks().size() ) );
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
  int subject_interface = 0;
  if( const std::optional<LeaseClaim> claim = m_leases.latestBroadcastClaim( uuid ); claim.has_value() )
    subject_interface = claim->interfaceIndex;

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
  if( !user.isValid() )
    return {};

  const std::optional<LeaseClaim> claim = m_leases.latestBroadcastClaim( user.privateUuid() );
  return claim.has_value() ? QSet<int>{ claim->interfaceIndex } : QSet<int>{};
}

bool Core::isHeardFirstHand( const QUuid& uuid ) const
{
  return m_leases.hasBroadcastClaim( uuid );
}

CircleSight::Facts Core::localSightFacts() const
{
  return CircleSight::Facts{ circles(), m_localNodeClass };
}

std::optional<CircleSight::Facts> Core::lastDeclaredSightFacts( const QUuid& uuid ) const
{
  return linkDeclaredSightFacts( m_userManager.findUserByUuid( uuid ) );
}

std::optional<bool> Core::declaredInSight( const User& user, const QUuid& uuid ) const
{
  const std::optional<CircleSight::Facts> on_link = linkDeclaredSightFacts( user );
  const std::optional<CirclesHeard::Heard> heard = m_circlesHeard.heardOf( uuid );
  const CircleSight::Facts mine = localSightFacts();
  if( on_link.has_value() && ( !heard.has_value() || m_circlesDeclaredOnLink.value( user.id() ) >= heard->notedAt ) )
    return CircleSight::inSight( mine, *on_link );
  if( heard.has_value() )
    return heard->isInSightOf( mine );
  if( m_outOfSightToldByHop.contains( uuid ) )
    return false; // a hop linked to both said so: neither a link nor an Announce of it tells us
  return std::nullopt;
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
  const std::optional<bool> in_sight = declaredInSight( m_userManager.findUserByUuid( uuid ), uuid );
  return in_sight.has_value() && !*in_sight;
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
  const std::optional<bool> in_sight = declaredInSight( user, user.privateUuid() );
  return in_sight.has_value() && !*in_sight;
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

  // Its Announce, if one of its bound ids was heard, judges it now; else
  // its preferences will. Only a link binds an id, so nobody else's
  // Announce can close this one.
  const User user = m_userManager.findUser( user_id );
  const std::optional<CirclesHeard::Heard> heard = m_circlesHeard.heardOf( user.privateUuid() );
  if( !heard.has_value() )
    return;
  if( heard->isInSightOf( localSightFacts() ) )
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
    if( isKnownOutOfSight( uuid ) ) // its link's word, when one declared later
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
    const bool link_decided = user.isValid() && linkDeclaredSightFacts( user ).has_value() && m_circlesDeclaredOnLink.value( user.id() ) >= expired.heard.notedAt;
    if( user.isValid() && !link_decided && isUserKnownOutOfSight( user.id() ) != !expired.heard.isInSightOf( mine ) )
      emit userSightChanged( user.id() );
  }
  noteLeasesDropped( m_leases.expire( now_msecs ), true );
  m_unboundAnnounces.removeIf( [ now_msecs ]( const auto& item ) { return item.value().expiresAtMsecs <= now_msecs; } );
  if( m_announceBindings.expire( now_msecs ) )
    emit announceBindingsChanged( m_announceBindings.bindings() );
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

  // Heard means a Broadcast claim of one of its ids: only a link binds an id
  // to it, so nobody else's Announce keeps the heard pace or holds back the
  // probe on silence.
  const bool is_heard = m_leases.hasBroadcastClaim( user.privateUuid() );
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
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no claim left for" << qPrintable( uuid.toString( QUuid::WithoutBraces ) ) << "(user id" << user_id << ")";
    emit leaseExpired( uuid, user_id );
  }
}

void Core::onOwnAnnounceIdsChanged( const QList<OwnAnnounceScope>& scopes )
{
  m_ownAnnounceScopes = scopes;
  m_ownAnnounceScopesAtMsecs = m_monotonicClock.elapsed();
  postAnnounceBindingsToLinkedPeers();
}

void Core::postAnnounceBindingsToLinkedPeers()
{
  const QSet<VNumber> linked = m_networkReachableUsers | m_bluetoothReachableUsers;
  for( VNumber user_id : linked )
    postAnnounceBinding( user_id );
}

QString Core::announceScopeOfLink( VNumber user_id ) const
{
  // The network the link runs over: its interface's scope when the peer is
  // on that network, the unicast runs' when it is reached across a router
  // (it heard the unicast Announce, if any).
  for( const PeerLink& link : m_peerLinks.links( user_id ) )
  {
    if( link.isBluetooth() || link.localAddress.isNull() )
      continue;
    for( const JoinedNetwork& network : m_networkClassifier.joinedNetworks() )
    {
      for( const QNetworkAddressEntry& entry : network.addressEntries )
      {
        if( NetworkAddress::normalizedHostAddress( entry.ip() ) != link.localAddress )
          continue;
        if( !link.remoteAddress.hostAddress().isInSubnet( entry.ip(), entry.prefixLength() ) )
          return SmartAnnounceIdSchedule::unicastScope();
        for( const OwnAnnounceScope& scope : m_ownAnnounceScopes )
        {
          if( scope.interfaceIndex == network.interfaceIndex )
            return scope.scope;
        }
      }
    }
    return SmartAnnounceIdSchedule::unicastScope();
  }
  return QString();
}

void Core::postAnnounceBinding( VNumber user_id )
{
  if( m_ownAnnounceScopes.isEmpty() )
    return;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return;

  const qint64 elapsed_secs = ( m_monotonicClock.elapsed() - m_ownAnnounceScopesAtMsecs ) / 1000;
  const auto current_of = []( const OwnAnnounceScope& scope ) { return AnnounceBindingEntry{ scope.currentId, 0, scope.currentProof }; };
  QList<AnnounceBindingEntry> entries;
  // **Scoped by who it is**: a person of our circle gets every id and the
  // next ones; anybody else only the id of the network its link runs over,
  // never another network's (which would tie the two to one device) nor a
  // next one (which would let it follow us after the link ends).
  if( isRelayContact( user_id ) )
  {
    for( const OwnAnnounceScope& scope : std::as_const( m_ownAnnounceScopes ) )
    {
      entries.append( current_of( scope ) );
      const qint64 takes_over_secs = std::max<qint64>( 0, static_cast<qint64>( scope.nextTakesOverInSecs ) - elapsed_secs );
      entries.append( AnnounceBindingEntry{ scope.nextId, static_cast<quint32>( std::max<qint64>( 1, takes_over_secs ) ), scope.nextProof } );
    }
  }
  else
  {
    const QString link_scope = announceScopeOfLink( user_id );
    const auto own = std::ranges::find( m_ownAnnounceScopes, link_scope, &OwnAnnounceScope::scope );
    if( own != m_ownAnnounceScopes.cend() )
      entries.append( current_of( *own ) );
  }

  AnnounceBindingPayload payload;
  payload.setEntries( entries ); // past c_maxEntries the ones after are not written
  payload.setProfileVersion( m_userManager.localUser().profile().lastModified() );
  payload.setAvatarVersion( m_userManager.localUser().avatar().lastModified() );
  sendToReachablePeer( user_id, Message( Message::Type::AnnounceBinding, payload.toByteArray() ) );
}

void Core::onAnnounceBindingReceived( VNumber user_id, const Message& message )
{
  bool ok = false;
  const AnnounceBindingPayload payload = AnnounceBindingPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a malformed AnnounceBinding from user id" << user_id;
    return;
  }
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return;
  const QUuid uuid = user.privateUuid();

  // **Every id proved, or none taken**: an id already bound to this peer
  // was proved before and costs nothing; one proof that fails ends the
  // message, so a peer that lies costs one verify.
  QList<QByteArray> ids;
  for( const AnnounceBindingEntry& entry : payload.entries() )
  {
    if( m_announceBindings.uuidOf( entry.id ) != uuid && !AnnounceBindingPayload::provesOwner( entry, uuid ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring an AnnounceBinding from user id" << user_id << "-- an id it does not prove its own";
      return;
    }
    ids.append( entry.id );
  }

  const QDateTime previous_profile_version = m_announceBindings.profileVersion( uuid );
  const QDateTime previous_avatar_version = m_announceBindings.avatarVersion( uuid );
  if( m_announceBindings.bind( uuid, ids, payload.profileVersion(), payload.avatarVersion() ) )
    emit announceBindingsChanged( m_announceBindings.bindings() );

  // An Announce of one of them heard before the link said whose: its claim now, not at its next renewal.
  const qint64 now_msecs = m_monotonicClock.elapsed();
  for( const QByteArray& id : std::as_const( ids ) )
  {
    const auto kept = m_unboundAnnounces.constFind( id );
    if( kept == m_unboundAnnounces.cend() )
      continue;
    const UnboundAnnounce unbound = *kept;
    m_unboundAnnounces.erase( kept );
    if( unbound.expiresAtMsecs > now_msecs )
      onBoundAnnounceHeard( uuid, unbound.heard, now_msecs );
  }
  if( m_peerLinks.hasLinks( user_id ) )
    noteAnnouncedChanges( user, previous_profile_version, previous_avatar_version );
}

void Core::releaseAnnounceBinding( VNumber user_id )
{
  if( isLinkedPeer( user_id ) )
    return;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;
  // As long as a claim of its ids may still be heard: the longest validity, stretched off a wire.
  const qint64 keep_msecs = static_cast<qint64>( m_announceConfig.validityMaxSecs ) * 1000 * std::max( 100, m_announceConfig.leaseWirelessStretchPercent ) / 100;
  m_announceBindings.release( user.privateUuid(), m_monotonicClock.elapsed() + keep_msecs );
}

QList<CircleNameCount> Core::circlesOfLinkedPeers() const
{
  QList<CircleList> lists;
  const QSet<VNumber> linked = m_networkReachableUsers | m_bluetoothReachableUsers;
  for( VNumber user_id : linked )
  {
    // Somebody we are connected with: never one being judged or closed for sight.
    if( m_pendingSight.contains( user_id ) || isUserKnownOutOfSight( user_id ) )
      continue;
    const User user = m_userManager.findUser( user_id );
    if( user.isValid() && !user.preferences().circles().isEmpty() )
      lists.append( user.preferences().circles() );
  }
  return CircleNameCount::countAll( lists );
}
