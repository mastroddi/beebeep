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
#include "CircleLinkToken.h"
#include "CircleSubjectToken.h"
#include "AnnounceBindingPayload.h"
#include "SmartAnnounceIdSchedule.h"
#include "Log.h"
#include "LogText.h"
#include "TextRules.h"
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

/** @brief A group's members in a stable order: ourselves first, then by id. */
QList<VNumber> groupSightOrder( const VNumberSet& members )
{
  QList<VNumber> ordered;
  for( VNumber member_id : members )
  {
    if( member_id != ID_LOCAL_USER )
      ordered.append( member_id );
  }
  std::ranges::sort( ordered );
  ordered.prepend( ID_LOCAL_USER );
  return ordered;
}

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
  // **Circles count everywhere; their tokens travel only under a network
  // password**: then this Announce came sealed by ours, and its tokens are
  // the sender's word -- none means no circles. Without a password it
  // carries none by design: it judges nothing, the link does (its
  // preferences, held until judged), and nothing is noted here.
  // Only the person's own key binds an id (onAnnounceBindingReceived()), so
  // it is the person's word.
  const SightPeer person{ user.id(), personKeyOf( user ) };
  const bool circles_count = hasNetworkPassword();
  const bool in_sight = !circles_count || declared.isInSightOf( localSightFacts() );

  // Sight next: out of it, the two installations do not exist for each
  // other -- no claim, so nothing counts it, asks a route for it or shows
  // it heard, and what its id claimed ends as at its Bye. What it
  // declared is still worth keeping: the dials asked for by anything but
  // this Announce.
  if( !in_sight )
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
                       << "from" << qPrintable( heard.address.toString() ) << "out of sight of our circles -- no claim ("
                       << announce.circleTokens().size() << "circle token(s) heard)";
    if( !isHeardFirstHand( uuid ) )
      m_heardUnreached.forget( uuid );
    if( is_known )
      refreshHeardInBroadcast( user );
    if( lease_gone )
      noteLeasesGone( { uuid } );
    // Its links too, if it has any: it changed its circles, or we judged a
    // link of it before its Announce said this -- this word is the latest.
    if( is_known && ( ( isLinkedPeer( user.id() ) && judgedKeysOf( user.id() ).contains( person.key ) ) || m_pendingSight.isWaiting( person ) ) )
      closeLinksForSight( person, LinkByeReason::OutOfSight );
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
  if( is_known && circles_count && m_pendingSight.isWaiting( person ) )
    admitPeer( person );
  // One attempt per id: a new id is a new start, a new network or a new period.
  m_heardUnreached.noteHeard( uuid, static_cast<quint32>( qHash( announce.id() ) ), now_msecs );
  if( is_known )
  {
    noteHeardFrom( user.id() ); // its own word, signed under the id its link bound
    refreshHeardInBroadcast( user );
    askLinkForTransfersPausedByItsLoss( user, heard.address );
  }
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
  const auto warn = [ this, &network_address, &outcome ]( const QString& who )
  {
    // While our own reach is refused (macOS's Local Network), the other PC is not the cause.
    const QString cause = m_localNetworkUnreachable ? QStringLiteral( "this computer's own reach of the local network is refused (on macOS the Local Network permission)" )
                                                    : QStringLiteral( "a firewall on that PC, or a network keeping devices apart" );
    qCWarning( lcCore ) << qPrintable( objectName() ) << "heard" << qPrintable( who ) << "at" << qPrintable( network_address.toString() )
                        << qPrintable( QStringLiteral( "but cannot connect (%1): %2" ).arg( outcome, cause ) );
  };

  const QList<QUuid> heard_there = m_leases.uuidsHeardAt( network_address );
  for( const QUuid& uuid : heard_there )
  {
    const User user = m_userManager.findUserByUuid( uuid );
    if( m_unreachableWarned.contains( uuid ) || ( user.isValid() && m_networkReachableUsers.contains( user.id() ) ) )
      continue;
    m_unreachableWarned.insert( uuid );
    const QString name = user.isValid() && !user.profile().displayName().isEmpty() ? user.profile().displayName() : uuid.toString( QUuid::WithoutBraces );
    warn( LogText::quoted( name ) );
  }
  if( !heard_there.isEmpty() )
    return;

  // **Nobody's lease there**: an Announce names nobody, so whoever no link
  // ever reached is heard only as an id without an owner. Said by address
  // alone, its port being the announcer's word, and not while a link stands
  // with that host: two dials crossed, and theirs arrived.
  const QHostAddress host = network_address.hostAddress();
  const bool heard_unnamed = std::ranges::any_of( m_unboundAnnounces, [ &network_address ]( const UnboundAnnounce& unbound ) { return unbound.heard.address == network_address; } );
  if( !heard_unnamed || m_unreachableHostsWarned.contains( host ) || m_unreachableHostsWarned.size() >= c_unboundAnnouncesMax )
    return;
  const bool linked_there = std::ranges::any_of( m_networkReachableUsers, [ this, &host ]( VNumber user_id )
  {
    return std::ranges::any_of( m_peerLinks.links( user_id ), [ &host ]( const PeerLink& link ) { return link.remoteAddress.hostAddress() == host; } );
  } );
  if( linked_there )
    return;
  m_unreachableHostsWarned.insert( host );
  warn( QStringLiteral( "somebody" ) );
}

void Core::onInboundLinkUp( const QHostAddress& peer_host, const QHostAddress& local_host )
{
  m_firewallWatcher.noteInboundLink( peer_host.toString(), local_host.toString(), static_cast<int>( m_localNetworks.joinedNetworks().size() ) );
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
  return declaredInSight( user, uuid, FarLists::Counted );
}

std::optional<bool> Core::declaredInSight( const User& user, const QUuid& uuid, FarLists far_lists ) const
{
  // **Reached only under another key, and in sight on its own word**: what
  // can change again (a dial, what is shown, a way) follows the link there
  // is. A decision with no way back asks the person's own words alone.
  if( far_lists == FarLists::Counted && user.isValid() && m_liveLinkWords.contains( user.id() ) )
  {
    const QByteArray key = sightKeyOf( user );
    const LiveLinkWord* word = key == personKeyOf( user ) ? nullptr : liveLinkWord( SightPeer{ user.id(), key } );
    if( word != nullptr && isDeclarationInSight( factsOf( *word ) ) )
      return true;
  }
  const std::optional<CircleSight::Facts> on_link = linkDeclaredSightFacts( user );
  const std::optional<CirclesHeard::Heard> heard = m_circlesHeard.heardOf( uuid );
  const CircleSight::Facts mine = localSightFacts();
  if( on_link.has_value() && ( !heard.has_value() || liveLinkWord( SightPeer{ user.id(), personKeyOf( user ) } )->arrival >= heard->notedAt ) )
    return isDeclarationInSight( *on_link );

  // A link gone: its word stays its latest, unless an Announce or a far
  // list not seen since came later.
  const auto kept = user.isValid() ? m_keptLinkWords.constFind( user.id() ) : m_keptLinkWords.constEnd();
  if( !on_link.has_value() && kept != m_keptLinkWords.constEnd() )
  {
    qint64 latest = kept->arrival;
    bool in_sight = kept->inSight;
    if( heard.has_value() && heard->notedAt > latest )
    {
      latest = heard->notedAt;
      in_sight = heard->isInSightOf( mine );
    }
    return in_sight || ( far_lists == FarLists::Counted && kept->farArrival > latest );
  }

  if( heard.has_value() )
    return heard->isInSightOf( mine );
  return far_lists == FarLists::Counted ? m_farSight.verdict( uuid ) : std::nullopt; // its own list, as a peer list carried it
}

bool Core::isOutOfSightByOwnWord( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return false;
  const std::optional<bool> in_sight = declaredInSight( user, user.privateUuid(), FarLists::LeftOut );
  return in_sight.has_value() && !*in_sight;
}

bool Core::isFarListInSight( const QUuid& subject, const QList<QByteArray>& tokens, const QByteArray& key ) const
{
  CircleSight::HeardFacts heard;
  heard.sharedWithMe = CircleSubjectToken::sharedBy( circles(), tokens, subject, key );
  heard.circleCount = static_cast<int>( std::min<qsizetype>( tokens.size(), CircleSubjectToken::c_maxCount ) );
  return CircleSight::inSight( localSightFacts(), heard );
}

QByteArray Core::farSubjectKey( const User& known_user, const QUuid& subject, const QByteArray& reported_key ) const
{
  if( known_user.isValid() && !known_user.e2ePublicKey().isEmpty() )
    return known_user.e2ePublicKey();
  const QByteArray hint_key = m_relayRoutingTable.hints().key( subject );
  return hint_key.isEmpty() ? reported_key : hint_key;
}

bool Core::isInSightAcrossAHop( VNumber user_id ) const
{
  return isInSightAcrossAHop( m_userManager.findUser( user_id ).privateUuid() );
}

bool Core::isInSightAcrossAHop( const QUuid& uuid ) const
{
  if( const std::optional<bool> in_sight = declaredInSight( m_userManager.findUserByUuid( uuid ), uuid ); in_sight.has_value() )
    return *in_sight;
  return CircleSight::inSight( localSightFacts(), CircleSight::HeardFacts{} ); // nothing declared: no circles
}

void Core::judgeFarSightAgain()
{
  QList<FarSightTable::Entry> now_in_sight; // dialed, and asked of their reporters
  const QList<QUuid> changed = m_farSight.rejudge( [ this, &now_in_sight ]( const FarSightTable::Entry& entry )
  {
    const bool in_sight = isFarListInSight( entry.subject, entry.tokens, entry.key );
    if( in_sight && !entry.inSight )
      now_in_sight.append( entry );
    return in_sight;
  } );
  if( changed.isEmpty() )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "our circles changed the sight of" << changed.size() << "far peer(s)";
  for( const QUuid& uuid : changed )
  {
    if( const User user = m_userManager.findUserByUuid( uuid ); user.isValid() )
      emit userUpdated( user.id() );
  }
  QHash<VNumber, QList<QUuid>> asked;
  for( const FarSightTable::Entry& entry : std::as_const( now_in_sight ) )
  {
    const QUuid& uuid = entry.subject;
    const VNumber reporter_id = entry.reporter;
    // The dial its entry was refused when it was out of sight: made now, not left for the next peer list.
    if( isShareableAddress( entry.address ) && !isKnownOutOfSight( uuid ) )
      emit directConnectRequested( entry.address, DialReason::Gossip, uuid );
    if( reporter_id == ID_INVALID || !m_networkReachableUsers.contains( reporter_id ) )
      continue; // its reporter gone: its next peer list brings it
    const User known = m_userManager.findUserByUuid( uuid );
    if( known.isValid() && !isKnownOnlyByGossip( known ) )
      continue; // a row with its own card already
    if( !known.isValid() && m_userManager.findUser( reporter_id ).preferences().relayMode() == UserPreferences::RelayMode::Off )
      continue; // a hint is a route: never through a reporter that relays nothing
    if( !known.isValid() && m_relayRoutingTable.noteHint( uuid, reporter_id, entry.key ) == GossipHintTable::KeyReport::Disagrees )
      m_networkStats.noteGossipHintKeyDisagreement();
    if( !known.isValid() )
    {
      m_relayRoutingTable.addCandidate( uuid, reporter_id );
      if( isShareableAddress( entry.address ) )
        m_relayRoutingTable.noteLastAddress( uuid, entry.address );
    }
    if( known.isValid() || mayMintFromCardsOf( m_userManager.findUser( reporter_id ).privateUuid() ) )
      asked[ reporter_id ].append( uuid );
  }
  for( auto it = asked.cbegin(); it != asked.cend(); ++it )
    requestIdentityCardsFrom( it.key(), it.value() );
}

std::optional<CircleSight::Facts> Core::linkDeclaredSightFacts( const User& user ) const
{
  // What a link of the person's own key still up brought. **Never what a
  // link that is gone brought**: saved with the row and shown, but the peer
  // may have changed it while away. **Never another key's**: the person did
  // not say it.
  if( !user.isValid() || user.isLocal() )
    return std::nullopt;
  const LiveLinkWord* word = liveLinkWord( SightPeer{ user.id(), personKeyOf( user ) } );
  if( word == nullptr )
    return std::nullopt;
  return factsOf( *word );
}

const LiveLinkWord* Core::liveLinkWord( const SightPeer& peer ) const
{
  const auto words = m_liveLinkWords.constFind( peer.userId );
  if( words == m_liveLinkWords.constEnd() )
    return nullptr;
  const auto word = words->constFind( peer.key );
  return word == words->constEnd() ? nullptr : &word.value();
}

CircleSight::Facts Core::factsOf( const LiveLinkWord& word )
{
  return CircleSight::Facts{ word.shared, word.declaration.nodeClass };
}

bool Core::isLinkOutOfSight( const SightPeer& peer ) const
{
  const User user = m_userManager.findUser( peer.userId );
  if( !user.isValid() || user.isLocal() )
    return false;
  if( peer.key == personKeyOf( user ) )
  {
    // With the far lists, as everywhere the verdict can change again; its link is here, so its own word leads.
    return isUserKnownOutOfSight( peer.userId );
  }
  const LiveLinkWord* word = liveLinkWord( peer );
  return word != nullptr && !isDeclarationInSight( factsOf( *word ) );
}

bool Core::isDeclarationInSight( const CircleSight::Facts& declared ) const
{
  return CircleSight::inSight( localSightFacts(), declared );
}

QString Core::networkKeyOf( const QHostAddress& local_address ) const
{
  const QHostAddress address = NetworkAddress::normalizedHostAddress( local_address );
  for( const JoinedNetwork& joined : m_localNetworks.joinedNetworks() )
  {
    for( const QNetworkAddressEntry& entry : joined.addressEntries )
    {
      if( NetworkAddress::normalizedHostAddress( entry.ip() ) == address )
        return networkKeyOf( joined );
    }
  }
  return QString();
}

QString Core::networkKeyOf( const JoinedNetwork& joined )
{
  return QStringLiteral( "%1|%2" ).arg( joined.interfaceIndex ).arg( joined.networkId );
}

void Core::rememberOutOfSight( VNumber user_id, const PeerLink& gone_link )
{
  if( hasNetworkPassword() )
    return; // its Announce's circle tokens bring it back
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) )
    return;
  const QByteArray key = linkKeyOf( user, gone_link );
  const LiveLinkWord* word = liveLinkWord( SightPeer{ user_id, key } );
  if( word == nullptr )
    return;
  // **Refused by us, or refusing us**: each side judges only itself, so a peer we accept may have closed on ours.
  const bool refused_us = m_refusedByPeerOutOfSight.contains( user_id );
  if( isDeclarationInSight( factsOf( *word ) ) && !refused_us )
    return;
  const QString network_key = networkKeyOf( gone_link.localAddress );
  if( network_key.isEmpty() )
    return; // learned on no network of ours: nowhere it could be dialed again
  m_outOfSightRedials.note( { user.privateUuid(), gone_link.remoteAddress, network_key, word->declaration, key } );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "remembers" << qPrintable( user.privateUuid().toString( QUuid::WithoutBraces ) ) << "at"
                     << qPrintable( gone_link.remoteAddress.toString() ) << "out of sight -- dialed when our circles bring it in";
}

void Core::forgetRedialJudgedAfresh( const User& user, const QByteArray& key )
{
  // Under the key it proves, another key's entry being another peer's. **Only a link on a network of ours**: over
  // Bluetooth or loopback its end remembers no address to dial, so the one kept would be lost (rememberOutOfSight()).
  if( !user.isValid() || liveLinkWord( SightPeer{ user.id(), key } ) == nullptr )
    return;
  const QList<PeerLink> links = m_peerLinks.links( user.id() );
  if( std::ranges::none_of( links, [ & ]( const PeerLink& link ) { return !link.isBluetooth() && linkKeyOf( user, link ) == key && !networkKeyOf( link.localAddress ).isEmpty(); } ) )
    return;
  m_outOfSightRedials.forget( user.privateUuid(), key );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );
}

void Core::onPeerRefusedOutOfSight( VNumber user_id )
{
  if( !m_liveLinkWords.contains( user_id ) )
    return; // nothing of it to judge again
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "does not accept us -- its link closed on our declaration";
  m_refusedByPeerOutOfSight.insert( user_id );
}

void Core::redialOutOfSightAfterKeyChange( const QUuid& uuid, const QByteArray& old_key )
{
  const std::optional<OutOfSightRedials::Entry> taken = m_outOfSightRedials.take( uuid, old_key );
  if( !taken.has_value() )
    return;
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );
  const User user = m_userManager.findUserByUuid( uuid );
  if( hasNetworkPassword() || !m_networkStarted || isUserBlocked( uuid ) || ( user.isValid() && m_networkReachableUsers.contains( user.id() ) ) )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "dials" << qPrintable( uuid.toString( QUuid::WithoutBraces ) )
                     << "once: its key changed, so what it declared out of sight no longer says anything";
  KnownAddress row;
  row.userUuid = uuid;
  row.networkAddress = taken->listenAddress;
  dialKnownAddresses( { row } );
}

void Core::redialComingIntoSight()
{
  if( hasNetworkPassword() || !m_networkStarted )
    return;
  // In sight of our new circles, read with the key it declared under: one of ours shared, none left, or a relay.
  const CircleList mine = circles();
  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  const QByteArray local_key = mp_e2eIdentity ? mp_e2eIdentity->publicKey() : QByteArray();
  const QList<OutOfSightRedials::Entry> taken = m_outOfSightRedials.takeInSight( [ & ]( const OutOfSightRedials::Entry& entry )
  {
    const CircleList shared = CircleLinkToken::sharedBy( mine, entry.declared.salt, entry.declared.tokens, entry.uuid, entry.e2eKey, local_uuid, local_key );
    return isDeclarationInSight( CircleSight::Facts{ shared, entry.declared.nodeClass } );
  } );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );
  QList<KnownAddress> rows;
  for( const OutOfSightRedials::Entry& entry : taken )
  {
    // **No row needed**: a peer refused while held for judgement leaves none, and is dialed all the same.
    const User user = m_userManager.findUserByUuid( entry.uuid );
    if( isUserBlocked( entry.uuid ) || ( user.isValid() && isLinkedPeer( user.id() ) ) )
      continue;
    KnownAddress row;
    row.userUuid = entry.uuid;
    row.networkAddress = entry.listenAddress;
    rows.append( row );
  }
  if( rows.isEmpty() )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "dials" << rows.size() << "peer(s) a link had found out of sight -- our circles bring them into sight";
  dialKnownAddresses( rows );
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

GroupSightRule::Person Core::groupSightPersonOf( VNumber user_id ) const
{
  if( user_id == ID_LOCAL_USER )
    return GroupSightRule::Person{ ID_LOCAL_USER, circles() };
  // A native row keeps the circles of ours its declaration proved; a 5.x
  // row its workgroups: ours among them are what it shares with us.
  return GroupSightRule::Person{ user_id, circles().sharedWith( m_userManager.findUser( user_id ).preferences().circles() ) };
}

std::optional<VNumber> Core::groupSightBlockerOf( VNumber group_id, VNumber user_id ) const
{
  return groupSightBlocker( group_id, user_id, true );
}

std::optional<VNumber> Core::groupSightBlocker( VNumber group_id, VNumber user_id, bool with_invitees ) const
{
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return std::nullopt;
  QList<GroupSightRule::Person> members;
  for( VNumber member_id : groupSightOrder( group.usersId() ) )
    members.append( groupSightPersonOf( member_id ) );
  if( with_invitees )
  {
    for( const GroupInvitationRecord& record : group.pendingInvitations() )
    {
      const VNumber invitee_id = record.isPending() ? m_userManager.findUserByUuid( record.inviteeUuid ).id() : ID_INVALID;
      if( invitee_id != ID_INVALID && !group.hasUser( invitee_id ) )
        members.append( groupSightPersonOf( invitee_id ) );
    }
  }
  return GroupSightRule::blockerOf( !circles().isEmpty(), groupSightPersonOf( user_id ), members );
}

QHash<VNumber, VNumber> Core::groupSightBlockers( VNumber group_id ) const
{
  QHash<VNumber, VNumber> blockers;
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || circles().isEmpty() )
    return blockers;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( group.hasUser( user.id() ) )
      continue;
    if( const std::optional<VNumber> blocker = groupSightBlockerOf( group_id, user.id() ); blocker.has_value() )
      blockers.insert( user.id(), *blocker );
  }
  return blockers;
}

QList<std::pair<VNumber, VNumber>> Core::groupMembersOutOfSightOfEachOther( VNumber group_id ) const
{
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup )
    return {};
  // Ourselves left out: we share all our circles with ourselves, and a
  // member sharing none with us was refused, or is the change the pairs warn of.
  QList<GroupSightRule::Person> members;
  for( VNumber member_id : groupSightOrder( group.usersId() ) )
  {
    if( member_id != ID_LOCAL_USER )
      members.append( groupSightPersonOf( member_id ) );
  }
  return GroupSightRule::pairsApart( !circles().isEmpty(), members );
}

void Core::warnGroupPairsApart( VNumber only_user_id )
{
  for( const Group& group : m_groupManager.customGroups() )
  {
    if( only_user_id == ID_INVALID || group.hasUser( only_user_id ) )
      warnGroupPairsApartIn( group.id() );
  }
}

void Core::warnGroupPairsApartIn( VNumber group_id )
{
  if( !m_savedDataLoaded )
    return; // the start's own judgement is taken at savedDataLoaded(), silently
  const Group group = m_groupManager.findGroup( group_id );
  if( !group.isValid() || group.groupType() != Group::CustomGroup || !group.isAdministeredHere() )
  {
    m_groupPairsApart.remove( group_id );
    return;
  }
  const QList<std::pair<VNumber, VNumber>> apart = groupMembersOutOfSightOfEachOther( group_id );
  const GroupSightJudgement judgement{ .members = group.usersId(),
                                       .pairsApart = QSet<std::pair<VNumber, VNumber>>( apart.cbegin(), apart.cend() ) };
  const auto known = m_groupPairsApart.constFind( group_id );
  if( known != m_groupPairsApart.constEnd() )
  {
    // **A line in our own copy, never sent**: addSystemLine() keeps it for this run only.
    for( const std::pair<VNumber, VNumber>& pair : apart )
    {
      if( known->pairsApart.contains( pair ) )
        continue;
      if( !known->members.contains( pair.first ) || !known->members.contains( pair.second ) )
        continue; // one has just joined: they never shared a circle of ours, as far as we saw
      const User first = m_userManager.findUser( pair.first );
      const User second = m_userManager.findUser( pair.second );
      qCDebug( lcCore ) << qPrintable( objectName() ) << "group id" << group_id << ": user ids" << pair.first << "and" << pair.second
                         << "no longer share any of our circles";
      addSystemLine( group_id, tr( "%1 and %2 no longer share any of your circles: they may not see each other in this group." )
                                 .arg( TextRules::nameOrFallback( first.profile().displayName(), first.privateUuid() ),
                                       TextRules::nameOrFallback( second.profile().displayName(), second.privateUuid() ) ) );
    }
  }
  m_groupPairsApart.insert( group_id, judgement );
}

void Core::setHoldsPeersUntilJudged( bool holds ) noexcept
{
  m_holdsPeersUntilJudged = holds;
}

bool Core::isLinkedPeer( VNumber user_id ) const noexcept
{
  return m_networkReachableUsers.contains( user_id ) || m_bluetoothReachableUsers.contains( user_id );
}

void Core::awaitSight( const SightPeer& peer )
{
  const std::optional<PendingSightTable::Entry> entry = m_pendingSight.entry( peer );
  if( !entry.has_value() )
    return;

  if( entry->state == PendingSightTable::State::Refused )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "closes a new link of user id" << peer.userId << "as its others --" << linkByeReasonName( entry->refusal );
    emit closePeerLinksRequested( peer.userId, entry->refusal, peer.key );
    return;
  }

  // Ours first, on this link, so that the peer can judge us as we judge
  // it: the outbox waits for a peer Online, and this one is not yet.
  // **Only our declaration before our verdict**: our preferences follow
  // once we accept it (handleTransportUp()).
  if( m_pendingSight.takeDeclarationToSend( peer ) )
    sendSightDeclaration( peer );

  // Its Announce, if one of its bound ids was heard in sight, admits it
  // now; else its preferences will judge. Only a link binds an id, so
  // nobody else's Announce can decide this one -- **and it is the
  // person's word**, which admits no other key. **Out of sight, never
  // closed here**: the Announce may be of an id the peer no longer uses
  // -- it joined our circles and moved to new ids since -- and a link
  // closed at once could never carry the declaration or the binding that
  // say so. Its AnnounceBinding closes it when it names that same id
  // (onAnnounceBindingReceived()); its declaration, when it is out.
  const User user = m_userManager.findUser( peer.userId );
  if( peer.key != personKeyOf( user ) )
    return;
  const std::optional<CirclesHeard::Heard> heard = m_circlesHeard.heardOf( user.privateUuid() );
  if( heard.has_value() && heard->isInSightOf( localSightFacts() ) )
    admitPeer( peer );
}

QByteArray Core::arrivingKeyOf( VNumber user_id, bool bluetooth ) const
{
  const User user = m_userManager.findUser( user_id );
  QByteArray first;
  for( const PeerLink& link : m_peerLinks.links( user_id ) )
  {
    if( link.isBluetooth() != bluetooth )
      continue;
    const QByteArray key = linkKeyOf( user, link );
    if( m_pendingSight.contains( SightPeer{ user_id, key } ) )
      return key;
    if( first.isEmpty() )
      first = key;
  }
  return first.isEmpty() ? sightKeyOf( user ) : first;
}

void Core::greetBesideAnotherKey( VNumber user_id )
{
  // What handleTransportUp() sends first and the other key's link withheld
  // (sendToReachablePeer()): now the pinned key's link carries it.
  offerPreferences( user_id );
  postAnnounceBinding( user_id );
  postIdentityRequests( m_userManager.findUser( user_id ) );
}

void Core::admitPeer( const SightPeer& held_peer )
{
  const SightPeer peer = held_peer;
  const VNumber user_id = peer.userId;
  const std::optional<PendingSightTable::Entry> entry = m_pendingSight.take( peer );
  if( !entry.has_value() )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "admits user id" << user_id << "-- in sight of our circles," << entry->held.size()
                     << "message(s) held for it";
  for( const QByteArray& key : m_pendingSight.keysOf( user_id ) )
    m_pendingSight.setMinted( SightPeer{ user_id, key }, false ); // somebody in sight has the row: no refusal takes it away now
  const bool beside_another_key = isLinkedPeer( user_id );
  if( entry->network.has_value() && !m_networkReachableUsers.contains( user_id ) )
    runPeerConnected( user_id, *entry->network, entry->declarationSent );
  if( entry->bluetooth && !m_bluetoothReachableUsers.contains( user_id ) )
    runBluetoothPeerConnected( user_id, entry->declarationSent );
  if( beside_another_key && peer.key == m_userManager.findUser( user_id ).e2ePublicKey() )
    greetBesideAnotherKey( user_id );
  // Withheld while it was held, and a returning peer's preferences may not come again to send them.
  sendLanEndpointsIfDue( user_id );
  // Each as it came: a relayed one keeps what the choke point reads of it
  // (a peer list relayed is refused, an answer in clear is not taken).
  for( const PendingSightTable::HeldMessage& held : entry->held )
  {
    const QScopedValueRollback<bool> relayed( m_deliveringRelayedMessage, held.relayed );
    const QScopedValueRollback<bool> plaintext( m_deliveringPlaintextRelay, held.plaintextRelay );
    onMessageReceived( user_id, held.message, peer.key );
  }
}

void Core::closeLinksForSight( const SightPeer& peer, LinkByeReason reason )
{
  if( m_pendingSight.isRefused( peer ) || m_linksClosingForSight.contains( peer ) )
    return; // closing already: every Announce of it would ask again

  // **Our declaration before the Bye, nothing else**: it is what the peer keeps to dial us again (OutOfSightRedials).
  // It is the first message of a link, and sent again on every link before a change of our circles is judged
  // (circlesSightChanged()) -- **except in one window**: a held peer whose declaration the network socket flushed
  // before the link was announced (two crossed dials), judged before awaitSight() sent ours. Sent here, with no
  // link recorded yet: the network's first usable link of the peer, the one that just carried its declaration, and
  // before the Bye that follows on the same queue. Bluetooth holds a link's messages until it is announced: no
  // such window there.
  if( m_pendingSight.takeDeclarationToSend( peer ) )
    sendSightDeclaration( peer );
  if( m_pendingSight.contains( peer ) )
    m_pendingSight.refuse( peer, reason, m_monotonicClock.elapsed() + m_keepaliveConfig.circlesHoldWaitMsecs );
  else
    m_linksClosingForSight.insert( peer );

  if( reason == LinkByeReason::OutOfSight )
    m_networkStats.notePeerClosedOutOfSight();
  else
    m_networkStats.notePeerClosedSightNotDeclared();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "closes every link of key" << peer.key.toHex().left( 16 ).constData() << "to user id" << peer.userId << "--" << linkByeReasonName( reason );
  emit closePeerLinksRequested( peer.userId, reason, peer.key );
}

QByteArray Core::sightKeyOf( const User& user ) const
{
  // **The key a link proves, not the pin**: a peer whose new key waits for
  // the person binds its declaration to the key it holds, and judging it on
  // the pin would close the link both ways and leave it nothing to confirm
  // on. Sight is not trust: what the person wrote still waits for the
  // confirmation. **The pin first** when some link proves it, as the
  // primary link is.
  const QByteArray& pinned = user.e2ePublicKey();
  const QByteArray person = personKeyOf( user );
  QByteArray proven;
  for( const PeerLink& link : m_peerLinks.links( user.id() ) )
  {
    const QByteArray key = linkKeyOf( user, link );
    if( key == person )
      return person;
    if( proven.isEmpty() || key == pinned )
      proven = key;
  }
  return proven.isEmpty() ? person : proven;
}

QByteArray Core::personKeyOf( const User& user )
{
  return user.isE2eKeyChangeUnconfirmed() ? QByteArray() : user.e2ePublicKey();
}

QByteArray Core::linkKeyOf( const User& user, const PeerLink& link )
{
  return link.staticKey.isEmpty() ? personKeyOf( user ) : link.staticKey;
}

QList<QByteArray> Core::judgedKeysOf( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( links.isEmpty() )
    return { user.e2ePublicKey() };
  QList<QByteArray> keys;
  for( const PeerLink& link : links )
  {
    const QByteArray key = linkKeyOf( user, link );
    if( !keys.contains( key ) && !m_pendingSight.contains( SightPeer{ user_id, key } ) )
      keys.append( key );
  }
  return keys;
}

void Core::moveKeylessSight( VNumber user_id, const QByteArray& old_key, const QByteArray& new_key )
{
  // A link that proves a key keeps its own name; one that proves none is named by the pin, which just moved.
  if( old_key == new_key )
    return;
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( !old_key.isEmpty() && std::ranges::none_of( links, []( const PeerLink& link ) { return link.staticKey.isEmpty(); } ) )
    return;
  m_pendingSight.rekey( SightPeer{ user_id, old_key }, new_key );
  if( m_linksClosingForSight.remove( SightPeer{ user_id, old_key } ) )
    m_linksClosingForSight.insert( SightPeer{ user_id, new_key } );
  const auto words = m_liveLinkWords.find( user_id );
  if( words != m_liveLinkWords.end() && words->contains( old_key ) && !words->contains( new_key ) )
    words->insert( new_key, words->take( old_key ) );
}

void Core::forgetWordsOf( const SightPeer& peer )
{
  if( const auto words = m_liveLinkWords.find( peer.userId ); words != m_liveLinkWords.end() )
  {
    words->remove( peer.key );
    if( words->isEmpty() )
      m_liveLinkWords.erase( words );
  }
  if( const auto bindings = m_bindingsOfOtherKeys.find( peer.userId ); bindings != m_bindingsOfOtherKeys.end() )
  {
    bindings->remove( peer.key );
    if( bindings->isEmpty() )
      m_bindingsOfOtherKeys.erase( bindings );
  }
}

void Core::takeKeyAsPerson( VNumber user_id )
{
  const QByteArray key = personKeyOf( m_userManager.findUser( user_id ) );
  if( key.isEmpty() )
    return;
  moveKeylessSight( user_id, QByteArray(), key );
  if( const auto kept = m_keptLinkWords.constFind( user_id ); kept != m_keptLinkWords.constEnd() && kept->key != key )
  {
    // The word of a key that is theirs no more: nothing says they are out of sight now, so they are dialed once.
    const QByteArray old_key = kept->key;
    m_keptLinkWords.erase( kept );
    redialOutOfSightAfterKeyChange( m_userManager.findUser( user_id ).privateUuid(), old_key );
  }
  applyLinkDeclaration( user_id );
  if( const auto bindings = m_bindingsOfOtherKeys.find( user_id ); bindings != m_bindingsOfOtherKeys.end() && bindings->contains( key ) )
  {
    const AnnounceBindingPayload binding = bindings->take( key );
    if( bindings->isEmpty() )
      m_bindingsOfOtherKeys.erase( bindings );
    onAnnounceBindingReceived( SightPeer{ user_id, key }, Message( Message::Type::AnnounceBinding, binding.toByteArray() ) );
  }
}

SightDeclarationPayload Core::sightDeclarationFor( const User& user, const QByteArray& key ) const
{
  const QByteArray local_key = mp_e2eIdentity ? mp_e2eIdentity->publicKey() : QByteArray();
  static_assert( SightDeclarationPayload::c_saltSize == CircleLinkToken::c_saltSize && SightDeclarationPayload::c_tokenSize == CircleLinkToken::c_size );
  const QByteArray salt = CircleLinkToken::freshSalt(); // a new one each time: two declarations compared tell nothing
  return SightDeclarationPayload( m_localNodeClass, salt, CircleLinkToken::declaration( circles(), salt, m_userManager.localUser().privateUuid(), local_key,
                                                                                        user.privateUuid(), key ) );
}

void Core::sendSightDeclaration( const SightPeer& peer )
{
  const User user = m_userManager.findUser( peer.userId );
  if( !user.isValid() )
    return;
  const Message message( Message::Type::SightDeclaration, sightDeclarationFor( user, peer.key ).toByteArray() );
  if( isRefusedByPeer( peer.userId, message ) )
    return;

  // **On a link of that key, never on the primary by default**: it is bound
  // to the key, so on another's link it reads as no circle shared and that
  // peer closes. The manager keeps to the key as well: the link may be gone,
  // or not announced to us yet (id 0), by the time this reaches it.
  const QList<PeerLink> links = m_peerLinks.links( peer.userId );
  const quint64 primary_link_id = m_peerLinks.primaryLinkId( peer.userId );
  const PeerLink* chosen = nullptr;
  for( const PeerLink& link : links )
  {
    if( linkKeyOf( user, link ) == peer.key && ( chosen == nullptr || link.linkId == primary_link_id || ( chosen->isBluetooth() && !link.isBluetooth() ) ) )
      chosen = &link;
    if( chosen != nullptr && chosen->linkId == primary_link_id )
      break;
  }
  const bool proves_none = chosen != nullptr ? chosen->staticKey.isEmpty() : false;
  const QByteArray only_key = proves_none ? QByteArray() : peer.key;
  if( chosen != nullptr ? chosen->isBluetooth() : primaryLinkIsBluetooth( peer.userId ) )
    emit sendBluetoothMessageRequested( peer.userId, message, chosen != nullptr ? chosen->linkId : 0, only_key );
  else
    emit sendMessageRequested( peer.userId, message, chosen != nullptr ? chosen->linkId : 0, std::nullopt, only_key );
}

CircleList Core::circlesSharedBy( const User& user, const LinkDeclaration& declaration, const QByteArray& key ) const
{
  const QByteArray local_key = mp_e2eIdentity ? mp_e2eIdentity->publicKey() : QByteArray();
  return CircleLinkToken::sharedBy( circles(), declaration.salt, declaration.tokens, user.privateUuid(), key, m_userManager.localUser().privateUuid(), local_key );
}

void Core::applyLinkDeclaration( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  const LiveLinkWord* word = user.isValid() ? liveLinkWord( SightPeer{ user_id, personKeyOf( user ) } ) : nullptr;
  if( word == nullptr )
    return;
  UserPreferences preferences = user.preferences();
  const CircleList shared = word->shared;
  const NodeClass node_class = word->declaration.nodeClass;
  if( preferences.circles() == shared && preferences.nodeClass() == node_class )
    return;
  const bool circles_changed = preferences.circles() != shared;
  preferences.setCircles( shared );
  preferences.setNodeClass( node_class );
  user.setPreferences( preferences );
  m_userManager.setUser( user );
  if( circles_changed )
    warnGroupPairsApart( user_id );
}

void Core::keepLinkWord( VNumber user_id )
{
  const QByteArray key = personKeyOf( m_userManager.findUser( user_id ) );
  const LiveLinkWord* word = liveLinkWord( SightPeer{ user_id, key } );
  if( word == nullptr )
    return; // its link declared nothing: no word to keep
  KeptLinkWord& kept = m_keptLinkWords[ user_id ];
  const bool in_sight = isDeclarationInSight( factsOf( *word ) );
  if( kept.inSight != in_sight )
    kept.farListsSeen.clear(); // its verdict changed: a list seen against the other one is news again
  kept.key = key;
  kept.declaration = word->declaration;
  kept.inSight = in_sight;
  kept.arrival = word->arrival;
  kept.farArrival = 0;
}

void Core::noteFarListAfterLinkWord( VNumber user_id, const QList<QByteArray>& tokens, bool in_sight )
{
  const auto kept = m_keptLinkWords.find( user_id );
  if( kept == m_keptLinkWords.end() )
    return;
  // **Deliberately by its content, never by the hop**: the subject's list
  // is the same whichever hop carries it, so a hop that still holds an
  // older one costs one dial, once, and its repeats nothing.
  const QByteArray list = tokens.join();
  if( kept->farListsSeen.contains( list ) )
    return;
  if( kept->farListsSeen.size() >= KeptLinkWord::c_maxFarListsSeen )
    kept->farListsSeen.removeFirst();
  kept->farListsSeen.append( list );
  // **In sight only**: the list is a hop's unsigned word. One that says out
  // is never taken against what the link proved -- any neighbour could shut
  // a person out with an empty one; it only takes back what an earlier far
  // list brought.
  kept->farArrival = in_sight ? ++m_sightDeclarationsArrived : 0;
}

void Core::judgeKeptLinkWordsAgain()
{
  for( auto it = m_keptLinkWords.begin(); it != m_keptLinkWords.end(); ++it )
  {
    const User user = m_userManager.findUser( it.key() );
    if( !user.isValid() )
      continue;
    // Every far list is news again, judged against our new circles: what
    // one said against the old ones is no verdict now.
    it->inSight = isDeclarationInSight( CircleSight::Facts{ circlesSharedBy( user, it->declaration, it->key ), it->declaration.nodeClass } );
    it->farListsSeen.clear();
    it->farArrival = 0;
  }
}

std::optional<qint64> Core::linkWordArrival( const User& user ) const
{
  if( !user.isValid() )
    return std::nullopt;
  if( const LiveLinkWord* word = liveLinkWord( SightPeer{ user.id(), personKeyOf( user ) } ); word != nullptr )
    return word->arrival;
  const auto kept = m_keptLinkWords.constFind( user.id() );
  if( kept == m_keptLinkWords.constEnd() )
    return std::nullopt;
  return kept->arrival;
}

void Core::onSightDeclarationReceived( const SightPeer& peer, const Message& message )
{
  const VNumber user_id = peer.userId;
  // **A relayed declaration is not one of a link**: its hop's word, or an origin that can say so on a link of its own.
  if( m_deliveringRelayedMessage )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a relayed SightDeclaration originating from user id" << user_id;
    return;
  }
  bool ok = false;
  const SightDeclarationPayload payload = SightDeclarationPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( user_id, message.type() );
    return;
  }
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return;

  // Only a peer linked, or held for its link, declares.
  const bool was_held = m_pendingSight.isWaiting( peer );
  if( !was_held && !isLinkedPeer( user_id ) && !m_pendingSight.contains( peer ) )
    return;

  // **Kept under the key its link proved, and the person's only when that is
  // theirs** (personKeyOf()): another key's, the pinned one still to confirm
  // included, decides its own links, and never writes the row, nor the word
  // kept when the link goes -- what withdraws a person's waiting messages.
  // The person's is read whoever else is linked beside it.
  const bool is_person = peer.key == personKeyOf( user );
  const LiveLinkWord* before = liveLinkWord( peer );
  const std::optional<CircleSight::Facts> facts_before = before != nullptr ? std::optional( factsOf( *before ) ) : std::nullopt;
  LiveLinkWord word;
  word.declaration = LinkDeclaration{ payload.salt(), payload.tokens(), payload.nodeClass() };
  word.shared = circlesSharedBy( user, word.declaration, peer.key );
  word.arrival = ++m_sightDeclarationsArrived; // weighed against an Announce by which came later
  m_liveLinkWords[ user_id ].insert( peer.key, word );
  forgetRedialJudgedAfresh( user, peer.key );
  if( is_person )
    applyLinkDeclaration( user_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << ( is_person ? "declared class" : "under a key that is not confirmed theirs declared class" )
                     << static_cast<int>( payload.nodeClass() ) << "and" << payload.tokens().size() << "token(s):" << word.shared.size() << "circle(s) of ours shared";

  // Judged on what it just declared, held or linked: out of sight, every
  // link of that key closes and nothing else of it is acted on.
  if( !isDeclarationInSight( factsOf( word ) ) )
  {
    closeLinksForSight( peer, LinkByeReason::OutOfSight );
    if( is_person )
      withdrawGroupCopiesOutOfSight();
    emit userUpdated( user_id );
    return;
  }

  // The same circles again, under fresh salts: kept above as the latest word, and nobody told, or a peer
  // repeating itself would have the list redrawn and the row saved each time.
  if( !was_held && facts_before.has_value() && facts_before->circles == factsOf( word ).circles && facts_before->nodeClass == word.declaration.nodeClass )
    return;
  emit userUpdated( user_id );
  if( !was_held )
  {
    updateDefaultGroupMembership( m_userManager.findUser( user_id ) );
    return;
  }
  // In sight: a peer held until now arrives, our preferences follow, and what it sent meanwhile.
  admitPeer( peer );
}

void Core::holdForSight( const SightPeer& peer, const Message& message )
{
  const qint64 message_bytes = message.toByteArray().size();
  const auto overflow = [ this ]( const SightPeer& closed )
  {
    m_networkStats.noteCirclesHoldOverflow();
    closeLinksForSight( closed, LinkByeReason::SightNotDeclared );
  };

  const qint64 total_max = m_keepaliveConfig.circlesHoldBytesTotal;
  while( m_pendingSight.heldBytes() + message_bytes > total_max )
  {
    const std::optional<SightPeer> largest = m_pendingSight.largestHolder();
    const qint64 sender_would_hold = m_pendingSight.heldBytesOf( peer ) + message_bytes;
    const std::optional<PendingSightTable::Entry> largest_entry = largest.has_value() ? m_pendingSight.entry( *largest ) : std::nullopt;
    const std::optional<PendingSightTable::Entry> sender_entry = m_pendingSight.entry( peer );
    const bool sender_pays = !largest_entry.has_value() || *largest == peer || sender_would_hold > largest_entry->heldBytes
                             || ( sender_would_hold == largest_entry->heldBytes && sender_entry.has_value()
                                  && sender_entry->openedOrder < largest_entry->openedOrder );
    if( sender_pays )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << peer.userId << "would hold the most of the" << total_max
                          << "bytes every peer may send before declaring its circles -- closing it";
      overflow( peer );
      return;
    }
    qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << largest->userId << "holds the most (" << largest_entry->heldBytes << "bytes) of the"
                        << total_max << "every peer may send before declaring its circles -- closing it to make room";
    overflow( *largest );
    if( m_pendingSight.heldBytesOf( *largest ) > 0 )
    {
      overflow( peer ); // never expected: a close that freed nothing would loop for ever
      return;
    }
  }

  switch( m_pendingSight.hold( peer, message, message_bytes, m_keepaliveConfig.circlesHoldBytesPerPeer, m_deliveringRelayedMessage, m_deliveringPlaintextRelay ) )
  {
    case PendingSightTable::Hold::Held:
      return;
    case PendingSightTable::Hold::Full:
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << peer.userId << "sent more than" << PendingSightTable::c_maxHeldMessages
                          << "messages before declaring its circles";
      break;
    case PendingSightTable::Hold::TooManyBytes:
      qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << peer.userId << "sent more than" << m_keepaliveConfig.circlesHoldBytesPerPeer
                          << "bytes before declaring its circles";
      break;
  }
  overflow( peer );
}

void Core::endHeldPeer( const SightPeer& peer, const PendingSightTable::Entry& entry )
{
  if( entry.linksToCome == 0 )
  {
    forgetUnjudgedPeer( peer, entry );
    return;
  }
  // Two links dialed at once: this one ended between the other's identity and its coming up. The other has our id for
  // it already, so the row stays, and it is held and judged as a first link.
  forgetWordsOf( peer );
  if( !isLinkedPeer( peer.userId ) )
    m_peerPreferencesOnTheirWay.remove( peer.userId );
  m_pendingSight.openAgain( peer, entry, m_monotonicClock.elapsed() + m_keepaliveConfig.circlesHoldWaitMsecs );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "keeps user id" << peer.userId << "held --" << entry.linksToCome << "link(s) of it still to come up";
}

void Core::forgetUnjudgedPeer( const SightPeer& peer, const PendingSightTable::Entry& entry )
{
  const VNumber user_id = peer.userId;
  forgetWordsOf( peer );
  if( !isLinkedPeer( user_id ) )
    m_peerPreferencesOnTheirWay.remove( user_id );
  if( !entry.minted )
    return; // known before: its row stays as it was, offline
  if( const QList<QByteArray> others = m_pendingSight.keysOf( user_id ); !others.isEmpty() )
  {
    m_pendingSight.setMinted( SightPeer{ user_id, others.first() }, true ); // another key waits under the same row: it answers for it now
    return;
  }

  // **Not a row something else names since**: a group snapshot taken
  // during the hold may list it; its row stays, as the inactive sweep
  // keeps one with traces.
  const User user = m_userManager.findUser( user_id );
  if( user.isValid() && !hasTraces( user ) && eraseUserRow( user ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "forgets user id" << user_id << "-- never in sight, its row made by its link alone";
}

void Core::expirePendingSight()
{
  for( const SightPeer& peer : m_pendingSight.due( m_monotonicClock.elapsed() ) )
  {
    const std::optional<PendingSightTable::Entry> entry = m_pendingSight.entry( peer );
    if( !entry.has_value() )
      continue;

    if( entry->state == PendingSightTable::State::Waiting && ( entry->network.has_value() || entry->bluetooth ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << peer.userId << "declared no circles in" << m_keepaliveConfig.circlesHoldWaitMsecs << "ms";
      closeLinksForSight( peer, LinkByeReason::SightNotDeclared );
      continue;
    }

    // No link of it ever came up, or its links outlived the refusal.
    if( const std::optional<PendingSightTable::Entry> taken = m_pendingSight.take( peer ); taken.has_value() )
      forgetUnjudgedPeer( peer, *taken );
  }
}

void Core::judgeSightAgain()
{
  const CircleSight::Facts mine = localSightFacts();

  // What each link declared, read against our new circles: the circles of ours it shares are its row's.
  // The rows after, in a pass of their own: writing one tells the outside, which may reach back here.
  for( auto words = m_liveLinkWords.begin(); words != m_liveLinkWords.end(); ++words )
  {
    const User user = m_userManager.findUser( words.key() );
    for( auto word = words->begin(); word != words->end(); ++word )
      word->shared = circlesSharedBy( user, word->declaration, word.key() );
  }
  for( VNumber user_id : m_liveLinkWords.keys() )
    applyLinkDeclaration( user_id );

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
    for( const QByteArray& key : judgedKeysOf( user_id ) )
    {
      if( const SightPeer peer{ user_id, key }; isLinkOutOfSight( peer ) )
        closeLinksForSight( peer, LinkByeReason::OutOfSight );
    }
  }

  // Held peers judge us on what we sent them: they get the new one.
  for( const SightPeer& peer : m_pendingSight.waiting() )
  {
    if( m_pendingSight.entry( peer )->declarationSent )
      sendSightDeclaration( peer );
  }

  // Far peers: each list we hold, against our new circles.
  judgeFarSightAgain();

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
    const std::optional<qint64> link_word = linkWordArrival( user );
    const bool link_decided = link_word.has_value() && *link_word >= expired.heard.notedAt;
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
    for( const JoinedNetwork& network : m_localNetworks.joinedNetworks() )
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
  // **Sent with no ids too**, while we announce on no network: it carries
  // our profile's and picture's stamps, which every link-up must bring.
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return;
  // **Only to a peer we accept**: one still waiting for our verdict, or
  // refused and closing, has our declaration and nothing else of ours --
  // a change of our ids, profile or picture tells it nothing.
  // **The key our messages go to**: another one waiting beside it changes nothing.
  if( const SightPeer peer{ user_id, sightKeyOf( user ) }; m_pendingSight.contains( peer ) || m_linksClosingForSight.contains( peer ) )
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

void Core::onAnnounceBindingReceived( const SightPeer& peer, const Message& message )
{
  const VNumber user_id = peer.userId;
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

  // **Only the person's own key binds**: another's would take the place of
  // the person's ids, or speak for their circles in its Announces. Kept, and
  // taken the moment that key is the person's (takeKeyAsPerson()).
  if( peer.key != personKeyOf( user ) )
  {
    m_bindingsOfOtherKeys[ user_id ].insert( peer.key, payload );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "keeps the AnnounceBinding of user id" << user_id << "apart -- its key is not confirmed theirs";
    return;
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
  // A link waiting to be judged that names, as its current id, the one an
  // Announce out of sight was heard under: that Announce is its word now.
  if( m_pendingSight.isWaiting( peer ) )
  {
    const std::optional<CirclesHeard::Heard> heard = m_circlesHeard.heardOf( uuid );
    if( heard.has_value() && ids.contains( heard->id ) && !heard->isInSightOf( localSightFacts() ) )
      closeLinksForSight( peer, LinkByeReason::OutOfSight );
  }
  // The connect-time requests that waited for this binding: its stamps decide now. Before the changes are noted, so
  // a newer version these requests ask for is not asked twice.
  if( m_identityRequestsAwaitingBinding.remove( user_id ) && m_peerLinks.hasLinks( user_id ) )
    postIdentityRequests( m_userManager.findUser( user_id ), true );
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
