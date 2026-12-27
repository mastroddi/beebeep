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

/**
 * @file CoreConnection.cpp
 * @brief Core member implementations for peer connection lifecycle: identity
 * resolution, connect/disconnect, incoming-message dispatch, and system
 * suspend/resume/network-online-state reactions.
 *
 * Split out of Core.cpp, which had grown too large, purely by topic --
 * same single Core class, same Core.h, no behavior change. See
 * CoreUser.cpp/CoreGroup.cpp/CoreChat.cpp for the other three slices.
 */

#include "Core.h"
#include "ColorPalette.h"
#include "IdentityCardPayload.h"
#include "IdentityCardsPayload.h"
#include "BirthDateRules.h"
#include "BluetoothTurnedOff.h"
#include "GossipPayload.h"
#include "PeerListDigestPayload.h"
#include "SecretStoreInterface.h"
#include "ListenPortStore.h"
#include "Log.h"
#include "LogText.h"
#include "ThreadHandOff.h"
#include "NetworkDefaults.h"
#include "NetworkPasswordStore.h"
#include "PeerCheckProtocol.h"
#include "PluginHost.h"
#include "RelayEnvelopeKeys.h"
#include "RelayEnvelopePayload.h"
#include "FrameCompression.h"
#include "SmartGossipAudience.h"
#include "UnknownTypeNoticePayload.h"
#include "UserAvatarRequestPayload.h"
#include "UserIdentityRequestPayload.h"
#include "UserPreferencesPayload.h"
#include "UserProfileRequestPayload.h"
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyBridgeSettings.h"
#endif

#include <QDateTime>
#include <QDebug>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QScopeGuard>
#include <QScopedValueRollback>

#include <algorithm>
#include <limits>
#include <optional>
#include <functional>
#include <utility>

#include <openssl/crypto.h>

namespace
{

/** The largest RelayRefusal passed back to the previous hop as received; a larger one is rebuilt from what this build reads (a reason and an id are a few dozen bytes). */
constexpr qsizetype c_maxPassedBackRefusalBytes = 4 * 1024;
/** How long a search waits for a network thread that says nothing: it reports every second, so this long only when it is gone. */
constexpr int c_searchSilenceTicks = 15;
/** Out-of-sight words kept, as a hop (pairs told) and as a receiver (peers told of): beyond it, no new one -- a pair is told again in sight at worst. */

constexpr auto c_useBonjourSettingsKey = "Network/UseBonjour";
constexpr auto c_preferIPv6SettingsKey = "Network/PreferIPv6";
constexpr auto c_searchDistanceSettingsKey = "Network/SearchDistance";
constexpr auto c_searchByNetworkSettingsKey = "Network/SearchByNetwork";
constexpr auto c_searchByBluetoothSettingsKey = "Network/SearchByBluetooth";
constexpr auto c_searchByBluetoothChosenSettingsKey = "Network/SearchByBluetoothChosen";
constexpr auto c_searchByMulticastSettingsKey = "Network/SearchByMulticast";
constexpr auto c_bluetoothHelloEpochSettingsKey = "Network/BluetoothHelloEpoch";

/** The high half of the sealed relay envelopes' replay counter, persisted at its first use in a start and whenever it moves (RelayReplayCounter). */
constexpr auto c_relayReplayEpochSettingsKey = "Network/RelayReplayEpoch";

/** @brief Whether message is origin_uuid's own identity card and nothing else, signed by the key it carries when verify_signature. */
bool carriesOwnCard( const Message& message, const QUuid& origin_uuid, bool verify_signature )
{
  return message.type() == Message::Type::IdentityCards && IdentityCardsPayload::carriesOnlyOwnCardOf( message.data(), origin_uuid, verify_signature );
}

} // anonymous namespace

VNumber Core::resolveIncomingPeerIdentity( const QUuid& peer_uuid, bool judged_on_link, const QByteArray& link_key )
{
  if( peer_uuid == m_userManager.localUser().privateUuid() )
  {
    // The peer announced our own persistent uuid: a loopback/NAT-reflection
    // self-connection, never a distinct remote peer. Reject it instead of
    // turning "ourselves" into a user.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "rejecting a connection announcing our own identity (self-connection)";
    return ID_INVALID;
  }

  if( isUserBlocked( peer_uuid ) )
  {
    // Deliberately checked before resolveOrMintUserId(): a blocked peer's
    // status/lastConnection must never update just because it dialed in
    // again, and a never-before-seen uuid that happens to be blocked (e.g.
    // its User row was later removed by inactive-user cleanup while the
    // block itself persisted) must never get minted into a fresh user
    // either. See blockUser()'s own doc comment for why this is the single
    // choke point for both directions, both transports.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "rejecting a connection from a blocked peer" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) );
    return ID_INVALID;
  }

  // resolveOrMintUserId() alone decides "returning peer vs. never seen
  // before"; the online-specific mutations below apply either way, since
  // a live connection is exactly what distinguishes this call site from
  // e.g. a bare member uuid found inside an incoming Group snapshot.
  const User known = m_userManager.findUserByUuid( peer_uuid );
  const bool was_already_known = known.isValid();
  const QByteArray key = link_key.isEmpty() ? personKeyOf( known ) : link_key;
  if( judged_on_link && !link_key.isEmpty() && was_already_known && !known.e2ePublicKey().isEmpty() && key != known.e2ePublicKey() )
  {
    // **Keys of their own under a person's uuid cost nothing to make**: a handful at once, the next refused. Never the
    // pinned one, which always finds its place, nor the one whose word we keep: the person's own, while a new key
    // pinned by itself waits to be confirmed.
    QSet<QByteArray> other_keys;
    for( const PeerLink& link : m_peerLinks.links( known.id() ) )
      other_keys.insert( linkKeyOf( known, link ) );
    for( const QByteArray& held_key : m_pendingSight.keysOf( known.id() ) )
      other_keys.insert( held_key );
    other_keys.remove( known.e2ePublicKey() );
    other_keys.remove( QByteArray() ); // a link that proved none
    const QByteArray kept_key = m_keptLinkWords.value( known.id() ).key;
    other_keys.remove( kept_key );
    if( key != kept_key && !other_keys.contains( key ) && other_keys.size() >= PendingSightTable::c_maxOtherKeys )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing another key under" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                           << "-- linked or waiting under" << other_keys.size() << "keys that are not the pinned one already";
      return ID_INVALID;
    }
  }
  const VNumber user_id = resolveOrMintUserId( peer_uuid );

  // Held before its row is announced below, so that nothing shows a peer
  // whose circles are not judged yet; a second link of a peer already in
  // sight is not held again -- **under the same key**: another key is judged on its own.
  if( judged_on_link && m_holdsPeersUntilJudged && !( isLinkedPeer( user_id ) && judgedKeysOf( user_id ).contains( key ) ) )
  {
    m_pendingSight.open( SightPeer{ user_id, key }, !was_already_known, m_monotonicClock.elapsed() + m_keepaliveConfig.circlesHoldWaitMsecs );
    m_pendingSight.noteLinkToCome( SightPeer{ user_id, key } );
  }

  // **Deliberately not User::Online here**: a resolved identity is not a
  // usable link yet -- the connection can still lose a duplicate round or
  // close before its manager announces it. The status follows the
  // reachability sets alone, in handleTransportUp()/handleTransportDown().
  User user = m_userManager.findUser( user_id );
  if( !user.lastConnection().isValid() )
    m_firstPreferencesAwaited.insert( user_id ); // never linked before: what it has is unknown until it says (knowsPreferencesOf())
  user.setLastConnection( m_clockGuard.now() );
  user.setLastSeenActiveDay( m_activeDayCalendar.today() );
  const bool was_hidden = user.isHidden();
  if( was_hidden )
  {
    // Back after the inactive-user sweep hid them: the same id, so their
    // private chat and every message are theirs again, and the lists show
    // them once more.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is back -- shown again after being hidden since active day" << user.hiddenSinceActiveDay();
    user.setHiddenSinceActiveDay( 0 );
  }
  m_userManager.setUser( user );
  emit userUpdated( user_id ); // persists the fresh lastConnection() -- see User::toJsonObject()'s own comment
  if( was_hidden && !isChatArchivedByHand( user_id ) )
    emit chatArchivedChanged( user_id, false ); // their private chat leaves "Archive" by itself

  if( was_already_known )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "recognized returning peer" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                       << "as user id" << user_id;
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "never-seen-before peer" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                       << "assigned new user id" << user_id;
  }

  return user_id;
}

bool Core::isOwnIdentityElsewhere( const QUuid& peer_uuid, const QByteArray& peer_static_key ) const
{
  // Our uuid with our own key is a self-connection (loopback, a NAT's
  // reflection); with another key, another installation carries it.
  return peer_uuid == m_userManager.localUser().privateUuid() && !peer_static_key.isEmpty() && mp_e2eIdentity
         && peer_static_key != mp_e2eIdentity->publicKey();
}

std::optional<IdentityInUseKind> Core::identityInUseKindOf( const QUuid& peer_uuid, const QByteArray& peer_static_key, const QByteArray& peer_run_id ) const
{
  if( isOwnIdentityElsewhere( peer_uuid, peer_static_key ) )
    return IdentityInUseKind::OtherKey;
  // **Our uuid and our key: the run id tells a copy from ourselves.** The
  // same run id is this very process (a loopback, a NAT's reflection);
  // none at all is a build before the field, which keeps today's silence.
  if( peer_uuid == m_userManager.localUser().privateUuid() && !peer_run_id.isEmpty() && !m_localRunId.isEmpty() && peer_run_id != m_localRunId )
    return IdentityInUseKind::OtherRun;
  return std::nullopt;
}

QByteArray Core::identityInUseTokenOf( const QByteArray& peer_static_key, const QByteArray& peer_run_id, IdentityInUseKind kind )
{
  // A copy shares our key: only its run id tells one copy from another.
  return kind == IdentityInUseKind::OtherRun ? peer_static_key + peer_run_id : peer_static_key;
}

void Core::setLocalRunId( const QByteArray& run_id )
{
  m_localRunId = run_id;
}

void Core::onIdentityInUseSeen( const QByteArray& token, const QString& where, IdentityInUseKind kind )
{
  // Every sighting holds the state, told or not: a link refused carries no T of its own, so ours at its shortest.
  m_identityInUseUntilMsecs = std::max( m_identityInUseUntilMsecs,
                                        m_monotonicClock.elapsed() + static_cast<qint64>( m_announceConfig.validityMinSecs ) * 1000 );
  // Its host's Announces keep it alive from now on (keepIdentityInUseHeardFrom()).
  if( const QHostAddress host( where ); !host.isNull() )
    m_identityInUseHosts.insert( NetworkAddress::normalizedHostAddress( host ).toString() );
  if( token.isEmpty() ? m_identityInUsePlaces.contains( where ) : m_identityInUseKeys.contains( token ) )
    return;
  if( token.isEmpty() )
    m_identityInUsePlaces.insert( where );
  else
    m_identityInUseKeys.insert( token );
  qCWarning( lcCore ) << qPrintable( objectName() ) << ( kind == IdentityInUseKind::OtherRun ? "a copy of this installation runs" : "another installation presents this identity" )
                      << "at" << qPrintable( where );
  if( kind == IdentityInUseKind::OtherKey )
    m_identityInUseOtherKeySeen = true;
  if( kind == IdentityInUseKind::OtherKey || !m_identityInUseOtherKeySeen )
  {
    m_identityInUseLastPlace = where;
    m_identityInUseIsCopy = kind == IdentityInUseKind::OtherRun;
    emit identityInUseChanged();
  }
  emit identityInUseElsewhere( where, kind );
}

void Core::keepIdentityInUseHeardFrom( const HeardAnnounce& heard, qint64 now_msecs )
{
  // **Never starts it**: only a link proves a key. An Announce names nobody,
  // so what keeps the warning alive is an Announce from a host where the
  // other installation was refused, for the T it declares -- clamped by our
  // own bounds as the lease clamps a peer's.
  if( m_identityInUseLastPlace.isEmpty() || !m_identityInUseHosts.contains( NetworkAddress::normalizedHostAddress( heard.address.hostAddress() ).toString() ) )
    return;
  const qint64 clamped_secs = std::min<qint64>( std::max<qint64>( heard.announce.validitySecs(), m_announceConfig.validityMinSecs ), m_announceConfig.validityMaxSecs );
  m_identityInUseUntilMsecs = std::max( m_identityInUseUntilMsecs, now_msecs + clamped_secs * 1000 );
}

void Core::expireIdentityInUse()
{
  if( m_identityInUseLastPlace.isEmpty() || m_monotonicClock.elapsed() < m_identityInUseUntilMsecs )
    return;
  qCInfo( lcCore ) << qPrintable( objectName() ) << "this identity no longer seen in use at" << qPrintable( m_identityInUseLastPlace )
                   << "for its lease: the warning ends";
  m_identityInUseLastPlace.clear();
  m_identityInUseIsCopy = false;
  m_identityInUseOtherKeySeen = false;
  m_identityInUsePlaces.clear();
  m_identityInUseKeys.clear();
  m_identityInUseHosts.clear();
  m_identityInUseUntilMsecs = 0;
  emit identityInUseChanged();
}

void Core::onIdentityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, Connection* connection, const QByteArray& peer_run_id,
                                          const QHostAddress& peer_address )
{
  if( peer_uuid.isNull() || connection == Q_NULLPTR )
    return;

  if( const std::optional<IdentityInUseKind> kind = identityInUseKindOf( peer_uuid, peer_static_key, peer_run_id ) )
  {
    emit identityInUseRefused( connection, identityInUseTokenOf( peer_static_key, peer_run_id, *kind ), *kind );
    return;
  }

  if( isRefusedKeyFor( peer_uuid, peer_static_key ) )
  {
    emit identityResolved( connection, ID_INVALID );
    return;
  }

  const User known = m_userManager.findUserByUuid( peer_uuid );
  if( !peer_address.isNull() && isNewIdentity( known ) && !m_newIdentityPace.trySpend( peer_address ) )
  {
    // Before a row is made: past its host's pace, an identity never met makes none.
    m_networkStats.noteNewIdentityRefused();
    if( m_newIdentityRefusals++ % 100 == 0 )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a new identity from" << qPrintable( peer_address.toString() )
                          << "-- its host brought more than its pace (newIdentitiesPerHostBurst, newIdentityRefillSecs); refusal" << m_newIdentityRefusals << "since start";
    emit identityResolved( connection, ID_INVALID );
    return;
  }

  const VNumber user_id = resolveIncomingPeerIdentity( peer_uuid, true, peer_static_key );
  if( user_id == ID_INVALID )
  {
    emit identityResolved( connection, ID_INVALID );
    return;
  }
  // Judged against the pin as it was before this link: a first pin it makes proves nothing yet.
  const User before = m_userManager.findUser( user_id );
  const bool proves_pinned_key = peer_static_key.isEmpty() || ( !before.e2ePublicKey().isEmpty() && before.e2ePublicKey() == peer_static_key );
  const bool always_admitted = isAlwaysAdmitted( before, peer_static_key );
  judgeProvenKey( user_id, peer_static_key, false );
  emit identityResolved( connection, user_id, proves_pinned_key, always_admitted );
}

void Core::onBluetoothIdentityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection,
                                                   const QByteArray& peer_run_id )
{
  if( peer_uuid.isNull() || connection == Q_NULLPTR )
    return;

  if( const std::optional<IdentityInUseKind> kind = identityInUseKindOf( peer_uuid, peer_static_key, peer_run_id ) )
  {
    onIdentityInUseSeen( identityInUseTokenOf( peer_static_key, peer_run_id, *kind ), QStringLiteral( "Bluetooth" ), *kind );
    emit bluetoothIdentityResolved( connection, ID_INVALID );
    return;
  }
  if( isRefusedKeyFor( peer_uuid, peer_static_key ) )
  {
    emit bluetoothIdentityResolved( connection, ID_INVALID );
    return;
  }
  if( isNewIdentity( m_userManager.findUserByUuid( peer_uuid ) ) && !m_newIdentityPace.trySpendOverBluetooth() )
  {
    // Before a row is made, as on the network: a radio presenting a fresh identity at every dial stops here.
    m_networkStats.noteNewIdentityRefused();
    if( m_newIdentityRefusals++ % 100 == 0 )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a new identity over Bluetooth -- strangers there brought more than their pace"
                          << "(newIdentitiesPerHostBurst, newIdentityRefillSecs); refusal" << m_newIdentityRefusals << "since start";
    emit bluetoothIdentityResolved( connection, ID_INVALID );
    return;
  }

  const VNumber user_id = resolveIncomingPeerIdentity( peer_uuid, true, peer_static_key );
  if( user_id != ID_INVALID )
  {
    judgeProvenKey( user_id, peer_static_key, true );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    if( m_userManager.findUser( user_id ).nativeProofAt().isValid() ) // a first key still to confirm proves nothing yet
      noteNativeProofOfLegacyPeer( user_id );
#endif
  }
  emit bluetoothIdentityResolved( connection, user_id );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void Core::onLegacyIdentityResolutionRequested( const QUuid& peer_uuid, LegacyConnection* connection, const NetworkAddress& peer_address )
{
  if( peer_uuid.isNull() || connection == Q_NULLPTR )
    return;

  if( peer_uuid == m_userManager.localUser().privateUuid() && !m_legacyOwnProfileSeen )
  {
    m_legacyOwnProfileSeen = true;
    qCWarning( lcCore ) << qPrintable( objectName() ) << "a BeeBEEP 5 at" << qPrintable( peer_address.toString() )
                        << "is open with our own profile -- refused as ourselves, the person is told once";
    emit legacyOwnProfileSeen();
  }

  if( isLegacyIdentityRefused( peer_uuid ) )
  {
    // A 5.x HELLO proves nothing (no key), and its uuid is the hash it wrote or one derived from an account and domain anyone can type.
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a BeeBEEP 5 connection presenting" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                        << "-- that identity has spoken the native protocol";
    emit legacyIdentityResolved( connection, ID_INVALID );
    return;
  }

  emit legacyIdentityResolved( connection, resolveIncomingPeerIdentity( peer_uuid, false ) );
}

bool Core::isLegacyIdentityRefused( const QUuid& peer_uuid ) const
{
  const User user = m_userManager.findUserByUuid( peer_uuid );
  if( !user.isValid() )
    return false;
  if( user.nativeProofAt().isValid() )
    return true;
  // A key on a row never known as 5.x is a new-generation identity's, whoever reported it.
  return !user.e2ePublicKey().isEmpty() && !isLegacyPeer( user.id() );
}

void Core::closeLegacyLinkOf( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  if( user.isLegacy() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "user id" << user_id
                        << "proved itself natively while a BeeBEEP 5 connection presents it -- that connection is closed";
    user.setLegacy( false );
    m_userManager.setUser( user );
  }
  // Every bridge link and offer of that uuid, open or not yet known here: the bridge looks them up itself.
  m_legacyLinkHosts.remove( user_id );
  emit legacyLinkCloseRequested( user.privateUuid() );
  noteNativeProofOfLegacyPeer( user_id );
}

void Core::onLegacyPeerConnected( VNumber user_id, const NetworkAddress& network_address, bool sends_receipts )
{
  if( sends_receipts )
    m_legacyPeersWithoutReceipts.remove( user_id );
  else
    m_legacyPeersWithoutReceipts.add( user_id );
  m_legacyPeerIds.add( user_id );
  m_legacyLinkHosts.insert( user_id, network_address.isHostAddressValid() ? network_address.hostAddress().toString() : QString() );
  if( isFirstKeyToConfirm( user_id ) )
    emit firstKeysToConfirmChanged();

  if( network_address.isHostAddressValid() )
    onDirectNetworkConnection( user_id, network_address.hostAddress() );

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLegacy() )
    return;

  user.setLegacy( true );
  // A legacy peer never relays (LegacyProtocolTranslator drops Relay and
  // PeerListGossip): no route may go through it, even one learned before
  // it was known as legacy.
  forgetRelayRoutesVia( user_id );
  // No userUpdated(): nothing here is persisted, and the bridge emits this
  // right before peerConnected(), whose userConnected() the UI follows.
  m_userManager.setUser( user );
}

void Core::notePlaceOfFirstKeyToConfirm( VNumber user_id, const PeerLink& link )
{
  if( !isFirstKeyToConfirm( user_id ) )
    return;
  User user = m_userManager.findUser( user_id );
  if( link.staticKey.isEmpty() || link.staticKey != user.e2ePublicKey() || !user.keyToConfirmFrom().isEmpty() || user.isKeyToConfirmOverBluetooth() )
    return;

  if( link.isBluetooth() )
    user.setKeyToConfirmOverBluetooth( true );
  else if( link.remoteAddress.isHostAddressValid() )
    user.setKeyToConfirmFrom( link.remoteAddress.hostAddress().toString() );
  else
    return;
  m_userManager.setUser( user );
  emit userUpdated( user_id ); // kept with the row
  emit firstKeysToConfirmChanged();
}

void Core::onLegacyPeerDisconnected( VNumber user_id )
{
  if( m_legacyLinkHosts.remove( user_id ) > 0 && isFirstKeyToConfirm( user_id ) )
    emit firstKeysToConfirmChanged();
}

bool Core::legacyBridgeEnabled() const
{
  return mp_settings ? LegacyBridgeSettings::isEnabled( *mp_settings ) : true;
}

bool Core::setLegacyBridgeEnabled( bool enabled )
{
  if( !mp_settings || enabled == LegacyBridgeSettings::isEnabled( *mp_settings ) )
    return false;

  LegacyBridgeSettings::setEnabled( *mp_settings, enabled );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "legacy bridge" << ( enabled ? "enabled" : "disabled" ) << "-- restarting network services";
  emit legacyBridgeEnabledChanged( enabled );
  restartNetworkServices();
  return true;
}

void Core::onLegacyKnownPeersLoaded( const QList<QUuid>& user_uuids )
{
  int newly_known = 0;
  for( const QUuid& user_uuid : user_uuids )
  {
    // The directory alone judges: a pinned E2E key says the peer once spoke
    // the native protocol, never that it still does -- a 6.x tried and left
    // for 5.x again keeps its key (and its 5.x client is then refused at
    // onLegacyIdentityResolutionRequested(); the saved mark is harmless).
    User user = m_userManager.findUserByUuid( user_uuid );
    if( !user.isValid() )
      continue;
    if( m_legacyPeerIds.add( user.id() ) ) // see isLegacyPeer() -- known legacy even while offline
      ++newly_known;

    // Saved by an earlier version in the grey of somebody offline: the colour the bridge gives them now.
    // **Their lastModified stays**: what they said of themselves has not changed, only how it is shown here.
    if( user.profile().color() == QLatin1String( ColorPalette::c_middleGrey ) )
    {
      user.profile().setColor( ColorPalette::neverGreyForUuid( user_uuid ) );
      m_userManager.setUser( user );
      emit userUpdated( user.id() );
    }
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "was named" << user_uuids.size() << "saved 5.x peer(s) by the bridge's directory --"
                    << newly_known << "newly known as legacy";
  if( newly_known > 0 )
    emit legacyPeersChanged();
}

void Core::onLegacyUsersLeftToNobody( const QList<QUuid>& user_uuids )
{
  int failed = 0;
  for( const QUuid& user_uuid : user_uuids )
  {
    const User user = m_userManager.findUserByUuid( user_uuid );
    if( user.isValid() )
      failed += failWaitingCopiesTo( user.id() );
  }
  if( failed == 0 )
    return;

  qCInfo( lcCore ) << qPrintable( objectName() ) << "marked not sent" << failed << "copy(ies) waiting for" << user_uuids.size()
                   << "user(s): the 5.x installation there now may not be the one they were written to";
  refreshWaitingMessages();
}

void Core::partFromLegacyInstallation( VNumber user_id, const char* why )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || !m_partedFromLegacy.add( user_id ) )
    return;

  qCInfo( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "parted from the 5.x installation it was known by --" << why;
  if( user.isLegacy() )
  {
    user.setLegacy( false );
    m_userManager.setUser( user );
  }
  m_legacyLinkHosts.remove( user_id );
  // In this order: the link closed, then the row nobody's on 5.x, so that when that 5.x is back it has one of its own.
  emit legacyLinkCloseRequested( user.privateUuid() );
  emit legacyPeerProvenNative( user.privateUuid() );
  onLegacyUsersLeftToNobody( { user.privateUuid() } );
}

void Core::onLegacySharedAccountsKnown( const QList<QUuid>& account_uuids )
{
  m_sharedLegacyAccounts = QSet<QUuid>( account_uuids.cbegin(), account_uuids.cend() );
  withdrawGroupCopiesOutOfSight(); // it judges both reasons
  for( const FirstKeyToConfirm& entry : firstKeysToConfirm() )
  {
    if( isLegacyAccountShared( m_userManager.findUser( entry.userId ).privateUuid() ) )
      partFromLegacyInstallation( entry.userId, "several 5.x people have its account" );
  }
}

bool Core::isLegacyAccountShared( const QUuid& account_uuid ) const
{
  return m_sharedLegacyAccounts.contains( account_uuid ) || m_sharedLegacyAccounts.contains( QUuid() );
}

void Core::onLegacyUpgradedInstallationMet( const QUuid& native_uuid, const QUuid& legacy_uuid )
{
  m_upgradedInstallations.insert( native_uuid, legacy_uuid );
  const User user = m_userManager.findUserByUuid( native_uuid );
  if( user.isValid() )
    considerLinkSuggestion( user.id() ); // its card may be here already
}

void Core::onLegacyKnownAddressesLoaded( const QList<KnownAddress>& addresses )
{
  for( const KnownAddress& address : addresses )
  {
    const User user = m_userManager.findUserByUuid( address.userUuid );
    if( !user.isValid() || isUserBlocked( address.userUuid ) )
      continue; // same filters as loadSavedKnownAddresses()

    // Marks nothing: whether its user is a 5.x peer came with onLegacyKnownPeersLoaded(), a saved address included.
    emit legacyConnectRequested( address.networkAddress, user.preferences().circles() );
  }
}

void Core::noteNativeProofOfLegacyPeer( VNumber user_id )
{
  if( !isLegacyPeer( user_id ) )
  {
    // Never met on 5.x, but maybe imported from it: the directory's row is a native peer's now.
    if( const User native = m_userManager.findUser( user_id ); native.isValid() )
      emit legacyPeerProvenNative( native.privateUuid() );
    return;
  }

  // No live bridge connection can be left to say otherwise: the first native proof closed it (closeLegacyLinkOf()).
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  m_legacyPeerIds.remove( user_id );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "proved a native identity while known as a 5.x peer -- no longer one";
  emit legacyPeerProvenNative( user.privateUuid() );
  emit legacyPeersChanged();
  if( !isLegacyAccountShared( user.privateUuid() ) ) // else nobody can say it is the same person
    noteLegacyPeerUpgraded( user_id );
}

bool Core::dropRefusedBirthDate( UserProfile& profile ) const
{
  const BirthDateRules::BirthDateProblem problem = BirthDateRules::birthDateProblem( profile.birthDate(), m_clockGuard.now().date() );
  if( problem == BirthDateRules::BirthDateProblem::None )
    return false;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "drops the old installation's birth date of the local user: the rule refuses it (problem"
                      << static_cast<int>( problem ) << ")";
  profile.setBirthDate( QDate() );
  return true;
}

int Core::importLegacyUsers( const QList<User>& users )
{
  int added = 0;
  for( const User& imported : users )
  {
    if( imported.privateUuid().isNull() || m_userManager.findUserByUuid( imported.privateUuid() ).isValid() )
      continue; // the local user is found too, so it is never imported
    if( isUserBlocked( imported.privateUuid() ) )
      continue; // the block outlives the row: the old installation never brings the person back

    User user = imported;
    user.setId( m_vnumberManager.newUserId() );
    user.setStatus( User::Offline );
    m_userManager.setUser( user );
    emit userUpdated( user.id() );
    ++added;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "imported" << added << "of" << users.size() << "user(s) from an old installation";
  return added;
}

int Core::importLegacyGroups( const QList<GroupPayload>& groups )
{
  int added = 0;
  for( const GroupPayload& payload : groups )
  {
    if( payload.uuid().isNull() || m_groupManager.findGroupByUuid( payload.uuid() ).isValid() )
      continue;

    const Group group = translateIncomingGroupPayload( payload );
    if( !m_groupManager.applyIncomingGroupUpdate( group, ID_LOCAL_USER ) )
      continue;
    emit groupUpdated( group.id() );
    ++added;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "imported" << added << "of" << groups.size() << "group(s) from an old installation";
  return added;
}

bool Core::importLegacyLocalProfile( const UserProfile& profile, const QByteArray& avatar_png )
{
  const UserProfile current = m_userManager.localUser().profile();
  UserProfile merged = current;
  auto fill = []( const QString& current_value, const QString& imported_value, const std::function<void( const QString& )>& set )
  {
    if( current_value.trimmed().isEmpty() && !imported_value.trimmed().isEmpty() )
      set( imported_value );
  };
  fill( current.displayName(), profile.displayName(), [ &merged ]( const QString& v ) { merged.setDisplayName( v ); } );
  fill( current.firstName(), profile.firstName(), [ &merged ]( const QString& v ) { merged.setFirstName( v ); } );
  fill( current.lastName(), profile.lastName(), [ &merged ]( const QString& v ) { merged.setLastName( v ); } );
  fill( current.email(), profile.email(), [ &merged ]( const QString& v ) { merged.setEmail( v ); } );
  fill( current.phoneNumber(), profile.phoneNumber(), [ &merged ]( const QString& v ) { merged.setPhoneNumber( v ); } );
  fill( current.info(), profile.info(), [ &merged ]( const QString& v ) { merged.setInfo( v ); } );
  fill( current.color(), profile.color(), [ &merged ]( const QString& v ) { merged.setColor( v ); } );
  if( !current.birthDate().isValid() && profile.birthDate().isValid() )
  {
    UserProfile imported = profile;
    if( !dropRefusedBirthDate( imported ) )
      merged.setBirthDate( imported.birthDate() );
  }

  bool changed = !( merged == current ) && updateLocalProfile( merged );
  if( !m_userManager.localUser().avatar().avatar().isValid() && !avatar_png.isEmpty() )
    changed = updateLocalAvatar( avatar_png ) || changed;
  return changed;
}

bool Core::importLegacyCircles( const CircleList& circles )
{
  if( circles.isEmpty() || isCirclesLocked() || !circleNames().isEmpty() )
    return false;
  return setCircles( circles ) == CircleRefusal::None;
}
#endif

void Core::onPeerConnected( VNumber user_id, const NetworkAddress& network_address, bool was_outbound_dial, bool via_discovery,
                            bool dialed_for_queued_messages, const QString& dialed_host_name, bool dialed_by_hand,
                            bool dialed_for_unicast_announce )
{
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  const PendingSightTable::NetworkArrival arrival{ network_address, was_outbound_dial, via_discovery, dialed_for_queued_messages,
                                                   dialed_host_name, dialed_by_hand, dialed_for_unicast_announce };
  const SightPeer peer{ user_id, arrivingKeyOf( user_id, false ) };
  if( m_pendingSight.contains( peer ) )
  {
    m_pendingSight.noteNetworkArrival( peer, arrival );
    awaitSight( peer );
    return;
  }

  runPeerConnected( user_id, arrival, false );
}

void Core::runPeerConnected( VNumber user_id, const PendingSightTable::NetworkArrival& arrival, bool declaration_sent )
{
  const NetworkAddress& network_address = arrival.address;
  const bool via_discovery = arrival.viaDiscovery;
  const bool dialed_for_unicast_announce = arrival.dialedForUnicastAnnounce;

  // Asked before handleTransportUp() queues this peer's connect-time
  // requests: "something still queued" must mean what waited for the dial.
  const SmartOutbox::Verdict waiting_queue = m_outbox.recipientReached( user_id, arrival.dialedForQueuedMessages );

  const bool network_address_dialable = network_address.isHostAddressValid() && network_address.isHostPortValid();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  bool upgraded_from_legacy = false;
#endif

  if( network_address_dialable )
  {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    // A native connection with a real address: the peer upgraded (a bridge
    // connection reaches here with no address) -- once its identity proved
    // itself. A first key the person has not confirmed yet keeps the 5.x mark.
    upgraded_from_legacy = m_userManager.findUser( user_id ).nativeProofAt().isValid() && m_legacyPeerIds.remove( user_id );
#endif

    // The address a later on-demand dial should try, should this peer
    // drop back to relayed: its own, fresher than what gossip once said.
    if( isShareableAddress( network_address ) )
      m_relayRoutingTable.noteLastAddress( m_userManager.findUser( user_id ).privateUuid(), network_address );

    User user = m_userManager.findUser( user_id );
    if( user.isValid() )
    {
      user.setNetworkAddress( network_address );
      m_userManager.setUser( user );

      persistKnownAddress( user, network_address, via_discovery, dialed_for_unicast_announce, arrival.dialedHostName, arrival.dialedByHand );
    }
  }

  handleTransportUp( user_id, m_networkReachableUsers, declaration_sent );

  // The direct network a peer was met on, recorded; a legacy peer arrives here
  // with no address and was recorded in onLegacyPeerConnected() instead.
  if( network_address.isHostAddressValid() )
    onDirectNetworkConnection( user_id, network_address.hostAddress() );
  // A contact is told our status at once when we are not Available.
  tellPresenceAtLinkUp( user_id );
  deviceNameSharingChanged( user_id ); // the network just recorded may be what makes them one

  // Reconnect-triggered file-transfer auto-resume -- fired for every
  // connection, first-ever or a genuine reconnect, harmlessly finding
  // nothing in the common case. See
  // fileTransferActiveRowsForPeerRequested()'s own doc comment.
  const User connected_user = m_userManager.findUser( user_id );
  if( connected_user.isValid() )
    emit fileTransferActiveRowsForPeerRequested( user_id, connected_user.privateUuid() );

  // Both sides, whoever dialed -- see pushConnectTimeGossip()'s own doc comment.
  pushConnectTimeGossip( user_id, network_address );

  // The link we dialed for this peer's queued messages is up: they leave now,
  // not on the tick (SmartOutbox decides).
  if( waiting_queue == SmartOutbox::Verdict::SendNow )
    drainOutboxFor( user_id );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Last: the line is read with this connection already in place.
  if( upgraded_from_legacy )
  {
    const QUuid peer_uuid = m_userManager.findUser( user_id ).privateUuid();
    emit legacyPeerProvenNative( peer_uuid );
    if( !isLegacyAccountShared( peer_uuid ) ) // else nobody can say it is the same person
      noteLegacyPeerUpgraded( user_id );
  }
#endif
}

QList<GossipEntry> Core::peerListEntriesFor( VNumber excluded_peer_id ) const
{
  QList<GossipEntry> other_peer_entries;
  if( excluded_peer_id != ID_INVALID && !isInGossipCircle( excluded_peer_id ) )
    return other_peer_entries; // a stranger is told about nobody

  for( VNumber other_id : std::as_const( m_networkReachableUsers ) )
  {
    if( other_id == excluded_peer_id )
      continue;

    const User other_user = m_userManager.findUser( other_id );
    if( !other_user.isValid() || !isShareableAddress( other_user.networkAddress() ) )
      continue; // nothing dialable known for this peer yet
    if( !isInGossipCircle( other_id ) )
      continue; // a stranger here is told about to nobody

    GossipEntry entry{ other_user.privateUuid(), other_user.networkAddress(), other_user.e2ePublicKey() };
    entry.subjectTokens = other_user.preferences().subjectTokens(); // copied, never read: each receiver judges it
    other_peer_entries.append( entry );
  }

  return other_peer_entries;
}

void Core::sendPeerListTo( VNumber peer_id )
{
  const QList<GossipEntry> entries = peerListEntriesFor( peer_id );
  const GossipPayload payload = GossipPayload::peerListAnswer( entries );
  if( !payload.isFullList() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "our peer list has" << entries.size() << "peers: the answer to user id" << peer_id
                         << "carries the first" << GossipPayload::c_maxEntries << "and is not a full list";
    m_networkStats.notePeerListAnswerCut();
  }
  post( peer_id, Message( Message::Type::PeerListGossip, payload.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::sendPeerListDigestTo( VNumber peer_id )
{
  PeerListDigestPayload digest;
  for( const GossipEntry& entry : peerListEntriesFor( peer_id ) )
    digest.addUuid( entry.userUuid );

  // Which world this digest describes, so refreshGossipDigestsToPeers()
  // can tell later that the peer is holding a picture that has moved on.
  m_peerListDigestSetVersions.insert( peer_id, m_reachablePeerSetVersion );
  post( peer_id, Message( Message::Type::PeerListDigest, digest.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::sendBootstrapPeerListRequestTo( VNumber peer_id )
{
  if( m_bootstrapPeerListRequestsSent >= m_gossipConfig.bootstrapRequests )
    return; // past the first peers of this bootstrap: the digest mechanism has a view to work from now

  const qint64 now_msecs = m_monotonicClock.elapsed();

  // The rule every request obeys. It cannot bite today --
  // handleTransportDown() drops this peer's gossip state, and the counter
  // above is only ever reset when the set is empty, i.e. after that has
  // happened for everybody -- but the rule belongs where the request is
  // sent, not in an invariant two functions away.
  if( !mayAskForPeerList( peer_id, now_msecs ) )
    return;

  // **Not stamped into m_peerListRequestSentAtMsecs**: a digest from
  // this same peer seconds later, about a peer it linked after
  // answering, must not wait 30 s behind the bootstrap. What a newcomer
  // can cost the answerer is still bounded by the answerer's own
  // minMsecsBetweenListAnswers, which mayAskForPeerList() respects from
  // our side.
  ++m_bootstrapPeerListRequestsSent;
  postPeerListRequest( peer_id, now_msecs );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "bootstrapping from user id" << peer_id << "-- asking for the full peer list ("
                     << m_bootstrapPeerListRequestsSent << "of" << m_gossipConfig.bootstrapRequests << ")";
}

void Core::pushConnectTimeGossip( VNumber new_peer_id, const NetworkAddress& new_peer_address )
{
  // **Nothing is sent to the new peer here**, neither the whole list
  // nor a digest of it: our own reachable set is by definition moving
  // at this instant -- it just gained this peer -- and a digest of a
  // moving set would make every node ask every other for its list at
  // startup. The peer is behind by definition (it has no entry in
  // m_peerListDigestSetVersions), so refreshGossipDigestsToPeers()
  // sends it one as soon as our set is quiet, from a complete picture.
  // One code path for the first digest and every later one.
  m_ticksSinceGossipDigest[ new_peer_id ] = 0;

  if( !isShareableAddress( new_peer_address ) )
    return; // nothing dialable to tell the others about this new peer

  // **A first meeting waits for the identity exchange**: with no signing
  // key pinned, "heard" cannot be said of this peer yet, and the event
  // would go to everybody -- including the peers hearing it on our
  // interface, which is every one of them on a flat LAN. Its
  // UserIdentity pins the key, or ends the exchange without one, and
  // releases it.
  if( m_userManager.findUser( new_peer_id ).signingPublicKey().isEmpty() )
  {
    m_joinEventsAwaitingIdentity.insert( new_peer_id );
    return;
  }

  gossipUpdatedPeerToOthers( new_peer_id );
}

void Core::releaseJoinEventAwaitingIdentity( VNumber peer_id )
{
  if( m_joinEventsAwaitingIdentity.remove( peer_id ) )
    gossipUpdatedPeerToOthers( peer_id );
}

bool Core::isShareableAddress( const NetworkAddress& network_address )
{
  return network_address.isHostAddressValid() && network_address.isHostPortValid() && !network_address.isIPv6LinkLocal();
}

void Core::gossipWithdrawnPeerToOthers( VNumber peer_id )
{
  const User peer_user = m_userManager.findUser( peer_id );
  if( !peer_user.isValid() || m_networkReachableUsers.isEmpty() )
    return;

  // Mirrors the announcing side: only a peer with a dialable address is ever
  // gossiped (pushConnectTimeGossip()/gossipUpdatedPeerToOthers()), so only
  // such a peer can have become anyone's relay route worth withdrawing.
  if( !isShareableAddress( peer_user.networkAddress() ) )
    return;

  GossipEntry withdrawn_entry;
  withdrawn_entry.userUuid = peer_user.privateUuid();
  withdrawn_entry.withdrawn = true;

  GossipPayload payload;
  payload.setEntries( { withdrawn_entry } );
  postGossipEventAbout( peer_id, payload.toByteArray() );
}

void Core::gossipUpdatedPeerToOthers( VNumber peer_id, bool to_every_mate )
{
  if( m_joinEventsAwaitingIdentity.contains( peer_id ) )
    return; // its join event is still held: releaseJoinEventAwaitingIdentity() sends the entry as it is then
  if( !isInGossipCircle( peer_id ) )
    return; // a stranger is told about to nobody

  const User peer_user = m_userManager.findUser( peer_id );
  if( !peer_user.isValid() || !isShareableAddress( peer_user.networkAddress() ) )
    return; // nothing dialable to tell anyone about this peer yet

  GossipPayload payload;
  GossipEntry entry{ peer_user.privateUuid(), peer_user.networkAddress(), peer_user.e2ePublicKey() };
  entry.subjectTokens = peer_user.preferences().subjectTokens(); // copied, never read: each receiver judges it
  payload.setEntries( { entry } );
  postGossipEventAbout( peer_id, payload.toByteArray(), to_every_mate );
}

void Core::postGossipEventAbout( VNumber peer_id, const QByteArray& payload_bytes, bool to_every_mate )
{
  // Looked up once: the same for every recipient. Empty (not heard) owes
  // the event to everybody, without a lookup per recipient.
  const QSet<int> subject_interfaces = heardInterfacesOf( peer_id );

  for( VNumber other_id : std::as_const( m_networkReachableUsers ) )
  {
    if( other_id == peer_id )
      continue;
    if( !isInGossipCircle( other_id ) )
      continue; // a stranger is told nothing

    // **Deliberately not for a new list**: hearing the subject gives its
    // address, not a sight of it where the two cannot link -- a blocked
    // port, another subnet behind the same interface. The list is what the
    // receiver judges it by, and it changes only when the subject's circles do.
    if( !to_every_mate && !subject_interfaces.isEmpty() && !SmartGossipAudience::isOwedEvent( subject_interfaces, heardInterfacesOf( other_id ) ) )
    {
      m_networkStats.noteGossipEventWithheld();
      continue; // it hears the subject itself, on the same interface
    }

    post( other_id, Message( Message::Type::PeerListGossip, payload_bytes ), SmartOutbox::Kind::FanOut );
  }
}

VNumber Core::usableRelayHopFor( VNumber user_id ) const
{
  // **Through a hop only in sight**: a word -- a link, an Announce, their own
  // list -- sharing one of our circles, or no circles of ours; with no word
  // yet they wait, as what they relay to us is dropped. The group admin's
  // way too. Judged here, at use, never when the route was noted, so a
  // change of circles opens or closes the way at once, with no new gossip.
  if( !isInSightAcrossAHop( user_id ) )
    return ID_INVALID;

  for( const Group& group : m_groupManager.customGroups() )
  {
    if( !group.usersId().contains( user_id ) )
      continue;

    for( VNumber admin_id : group.adminsId() )
    {
      if( admin_id == user_id || admin_id == ID_LOCAL_USER )
        continue;

      if( isRelayingHop( m_userManager.findUser( admin_id ) ) )
        return admin_id;
    }
  }

  const auto is_contacts_only_hop = [ this ]( VNumber hop_id ) { return isContactsOnlyRelayHop( hop_id ); };
  for( VNumber hop_id : m_relayRoutingTable.candidatesFor( m_userManager.findUser( user_id ).privateUuid(), is_contacts_only_hop ) )
  {
    if( isRelayingHop( m_userManager.findUser( hop_id ) ) )
      return hop_id;
  }

  return ID_INVALID;
}

VNumber Core::usableForwardingHopFor( const QUuid& final_recipient_uuid, VNumber arrived_from_id ) const
{
  const auto is_contacts_only_hop = [ this ]( VNumber hop_id ) { return isContactsOnlyRelayHop( hop_id ); };
  for( VNumber hop_id : m_relayRoutingTable.candidatesFor( final_recipient_uuid, is_contacts_only_hop ) )
  {
    if( hop_id == arrived_from_id )
      continue; // split horizon -- see this method's own doc comment

    if( isRelayingHop( m_userManager.findUser( hop_id ) ) )
      return hop_id;
  }

  return ID_INVALID;
}

bool Core::isRelayingHop( const User& hop ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( hop.isLegacy() )
    return false; // an old 5.x peer cannot carry a Relay envelope, whatever preferences it was given
#endif
  return hop.isValid() && hop.status() == User::Online && !isUserBlocked( hop.privateUuid() )
      && hop.preferences().relayMode() != UserPreferences::RelayMode::Off;
}

bool Core::isContactsOnlyRelayHop( VNumber hop_id ) const
{
  return m_userManager.findUser( hop_id ).preferences().relayMode() == UserPreferences::RelayMode::ContactsOnly;
}

bool Core::isInGossipCircle( VNumber user_id ) const
{
  if( m_localNodeClass == NodeClass::Relay )
  {
    const User user = m_userManager.findUser( user_id );
    return user.isValid() && user_id != ID_LOCAL_USER && !isUserBlocked( user.privateUuid() );
  }
  return isNetworkMate( user_id );
}

bool Core::isNetworkMate( VNumber user_id ) const
{
  if( isRelayContact( user_id ) )
    return true;
  if( !hasNetworkPassword() || isLegacyPeer( user_id ) )
    return false;
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || isUserBlocked( user.privateUuid() ) )
    return false;
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  return std::ranges::any_of( links, []( const PeerLink& link ) { return !link.isDisputed; } );
}

void Core::refreshGossipCircleOf( VNumber user_id )
{
  if( !m_networkReachableUsers.contains( user_id ) )
    return; // not linked: nothing was said about it, and it hears nothing
  // **Both are harmless when nothing changed**: an update refreshes what a
  // recipient holds, a withdrawal of what it never held is ignored.
  if( isInGossipCircle( user_id ) )
    gossipUpdatedPeerToOthers( user_id );
  else
    gossipWithdrawnPeerToOthers( user_id );
  ++m_reachablePeerSetVersion; // every peer's digest is due again: a list it may now hear, or one that lost an entry
}

bool Core::isRelayContact( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user_id == ID_LOCAL_USER || isUserBlocked( user.privateUuid() ) )
    return false;

  if( effectiveRelationship( user_id ) == User::Contact )
    return true;

  for( const Group& group : m_groupManager.customGroups() )
  {
    if( group.hasUser( ID_LOCAL_USER ) && group.hasUser( user_id ) )
      return true;
  }
  return false;
}

std::optional<RelayRefusalPayload::Reason> Core::relayAdmissionRefusal( const RelayEnvelopePayload& envelope, VNumber final_recipient_id, qint64 envelope_bytes, const QUuid& neighbour_uuid )
{
  const UserPreferences::RelayMode local_mode = m_userManager.localUser().preferences().relayMode();
  if( local_mode == UserPreferences::RelayMode::Off )
    return RelayRefusalPayload::Reason::RelayDisabled;

  if( local_mode == UserPreferences::RelayMode::ContactsOnly )
  {
    const User origin = m_userManager.findUserByUuid( envelope.originUuid() );
    if( !( origin.isValid() && isNetworkMate( origin.id() ) ) && !isNetworkMate( final_recipient_id ) )
      return RelayRefusalPayload::Reason::OutsideRelayScope;
  }

  const QUuid link_origin_key = QUuid::createUuidV5( neighbour_uuid, envelope.originUuid().toRfc4122() );
  if( !m_relayNeighbourRateLimiter.canConsume( neighbour_uuid, envelope_bytes ) || !m_relayRateLimiter.canConsume( link_origin_key, envelope_bytes ) )
    return RelayRefusalPayload::Reason::RateLimited;
  const bool spent = m_relayNeighbourRateLimiter.tryConsume( neighbour_uuid, envelope_bytes ) && m_relayRateLimiter.tryConsume( link_origin_key, envelope_bytes );
  Q_ASSERT( spent ); // checked just above, on this thread
  Q_UNUSED( spent )

  return std::nullopt;
}

void Core::onRelayMessageReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const RelayEnvelopePayload envelope = RelayEnvelopePayload::fromByteArray( message.data(), &ok );

  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // Before anything else, delivery and forwarding alike: a copy of an
  // envelope already handled (resent over a second link, or looping back)
  // must not be delivered or forwarded twice, nor refused a second time.
  if( !m_relayEnvelopeDeduplicator.recordIfNew( envelope.envelopeId() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a copy of Relay envelope" << qPrintable( envelope.envelopeId().toString( QUuid::WithoutBraces ) )
                       << "from user id" << sender_user_id;
    return;
  }

  // **Sealed or not relayed**: in clear, a relay
  // carries only its origin's own identity card, the key a seal needs.
  // Anything else in clear is dropped, addressed here or to forward: no
  // origin of ours writes it, so it is a hop's forgery or a broken peer, and
  // nothing in it would be bound to anyone. The shape is checked here, the
  // card's signature only where it is taken (deliverRelayEnvelopeHere()).
  if( !envelope.isE2eEncrypted() )
  {
    bool inner_ok = false;
    const Message inner = Message::fromByteArray( envelope.wrappedMessageBytes(), &inner_ok );
    if( !inner_ok || !carriesOwnCard( inner, envelope.originUuid(), false ) )
    {
      m_networkStats.noteRelayEnvelopePlainRefused();
      if( firstRelayDropFrom( sender_user_id, RelayDrop::PlainNotOwnCard ) )
        qCWarning( lcCore ) << qPrintable( objectName() ) << "dropped a Relay envelope originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                            << "handed over by user id" << sender_user_id
                            << "-- it came in clear, wrapping anything but its origin's own card; further ones like it from this neighbour are logged at debug level";
      else
        qCDebug( lcCore ) << qPrintable( objectName() ) << "dropped a Relay envelope originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                          << "handed over by user id" << sender_user_id << "-- it came in clear, wrapping anything but its origin's own card";
      return;
    }
  }

  // findUserByUuid() answers our own uuid with the local user, so its id is
  // the correct "is this envelope addressed to me" check. **Looked up, never
  // minted**: the recipient is whatever uuid the sender wrote, and forwarding
  // needs only the routes, which go by uuid.
  const User final_recipient = m_userManager.findUserByUuid( envelope.finalRecipientUuid() );
  const VNumber final_recipient_id = final_recipient.isValid() ? final_recipient.id() : ID_INVALID;

  if( final_recipient_id == ID_LOCAL_USER )
  {
    deliverRelayEnvelopeHere( sender_user_id, message, envelope, -1 );
    return;
  }

  // Not addressed here: this device is being asked to forward it further --
  // only if its own relay setting agrees.
  if( const std::optional<RelayRefusalPayload::Reason> refusal = relayAdmissionRefusal( envelope, final_recipient_id, message.data().size(), m_userManager.findUser( sender_user_id ).privateUuid() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing a Relay envelope for" << qPrintable( envelope.finalRecipientUuid().toString( QUuid::WithoutBraces ) )
                       << "from user id" << sender_user_id << "-- relay setting, scope or rate limit, reason" << static_cast<int>( *refusal );
    sendRelayRefusal( sender_user_id, envelope.envelopeId(), *refusal );
    return;
  }

  if( envelope.hopCount() == 0 )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing a Relay envelope for" << qPrintable( envelope.finalRecipientUuid().toString( QUuid::WithoutBraces ) )
                       << "-- hop count exhausted";
    sendRelayRefusal( sender_user_id, envelope.envelopeId(), RelayRefusalPayload::Reason::HopLimitReached );
    return;
  }

  // A directly-reachable final recipient always wins over the routing
  // table: RelayRoutingTable only ever holds candidates for a peer this
  // device learned about via gossip (onGossipMessageReceived()'s sole
  // addCandidate() call site) -- a peer this device happens to already be
  // directly connected to (e.g. the middle hop of a 3-node chain, directly
  // connected to both ends) may have no candidate at all, and would
  // otherwise be wrongly dropped here as "no known reachable next hop".
  //
  // Deliberately the routing table's candidates here (usableForwardingHopFor()),
  // never usableRelayHopFor()'s admin preference: that preference is an
  // origin-only decision (see its own doc comment) -- applying it at every forwarding hop too would let
  // two online admins who both can't reach the recipient directly forward
  // the envelope back and forth to each other (each picking the other as
  // "the admin") until hopCount() happens to run out, wasting hops that
  // could have made real progress via the ordinary gossip path instead.
  const bool final_recipient_directly_online = final_recipient.status() == User::Online;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A final recipient reached through the bridge cannot take a Relay
  // envelope (LegacyProtocolTranslator drops it), and no other hop reaches
  // it natively either: tell the sender at once instead of losing it.
  if( final_recipient_directly_online && final_recipient.isLegacy() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing a Relay envelope for" << qPrintable( envelope.finalRecipientUuid().toString( QUuid::WithoutBraces ) )
                       << "-- reached only through the legacy bridge";
    sendRelayRefusal( sender_user_id, envelope.envelopeId(), RelayRefusalPayload::Reason::NoRoute );
    return;
  }
#endif
  const VNumber next_hop_id = final_recipient_directly_online ? final_recipient_id : usableForwardingHopFor( envelope.finalRecipientUuid(), sender_user_id );
  if( next_hop_id == ID_INVALID )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing a Relay envelope for" << qPrintable( envelope.finalRecipientUuid().toString( QUuid::WithoutBraces ) )
                       << "-- no known reachable next hop";
    sendRelayRefusal( sender_user_id, envelope.envelopeId(), RelayRefusalPayload::Reason::NoRoute );
    return;
  }

  // The received bytes, only the hop count rewritten: whatever a
  // newer origin appended to the envelope reaches the next hop as it
  // was sent.
  // Clamped first: no origin of ours gives more than c_initialHopCount, so a
  // larger count is a peer's, and would let one frame circle a cycle that long.
  const quint8 hops_left = static_cast<quint8>( std::min( envelope.hopCount(), RelayEnvelopePayload::c_initialHopCount ) - 1 );
  sendToReachablePeer( next_hop_id, Message( Message::Type::Relay, RelayEnvelopePayload::withHopCount( message.data(), hops_left ) ) );
  m_relayEnvelopeTracker.recordForwarded( envelope.envelopeId(), envelope.finalRecipientUuid(), next_hop_id, sender_user_id );
}

void Core::deliverRelayEnvelopeHere( VNumber sender_user_id, const Message& message, const RelayEnvelopePayload& envelope, qint64 released_held_at )
{
  const bool released = released_held_at >= 0;
  // **Looked up, not minted, until the envelope opens**: the origin is
  // whatever uuid a hop wrote, and a row for every uuid that never opens
  // would let any linked neighbour fill the user list. A sealed one mints
  // once it opened; a plain one as before.
  const User known_origin = m_userManager.findUserByUuid( envelope.originUuid() );
  VNumber origin_id = known_origin.isValid() ? known_origin.id() : ID_INVALID;
  // Warned once per neighbour and kind, a debug line after: a peer must never be able to flood the log.
  const auto report_drop = [ this, sender_user_id, &envelope ]( RelayDrop kind, const char* what )
  {
    if( firstRelayDropFrom( sender_user_id, kind ) )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "dropped a Relay envelope originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                          << "--" << what << "; further ones like it from this neighbour are logged at debug level";
    else
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropped a Relay envelope originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                        << "--" << what;
  };

  QByteArray wrapped_message_bytes = envelope.wrappedMessageBytes();
  if( envelope.isE2eEncrypted() )
  {
    // Someone known only from gossip has the key gossip reported; opening with it makes the row, below.
    const QByteArray origin_e2e_key = known_origin.isValid() ? known_origin.e2ePublicKey() : m_relayRoutingTable.hints().key( envelope.originUuid() );
    // Sealed to us by an origin whose key we do not hold yet: the two ends pin each other's keys at different moments.
    // Held as received until it is pinned (releaseHeldRelayEnvelopes()), never opened before.
    if( mp_e2eIdentity && origin_e2e_key.isEmpty() && !released && holdRelayEnvelope( sender_user_id, message, envelope.originUuid(), "until its E2E key is pinned" ) )
      return;
    // **A gossiped key makes a row on its reporter's budget**: the reporter
    // chose both the uuid and the key, so "it opened" proves only that the
    // reporter sealed it -- one neighbour could otherwise mint rows and
    // private chats at will. Charged as a card's row is (cardRowsPerNeighbour).
    // **The key's reporter, never the hop it came through**: the charge for the cap moves with the routes, this one never.
    QUuid hint_reporter_uuid;
    if( !known_origin.isValid() && !origin_e2e_key.isEmpty() )
    {
      hint_reporter_uuid = m_userManager.findUser( m_relayRoutingTable.hints().keyReportedBy( envelope.originUuid() ) ).privateUuid();
      if( hint_reporter_uuid.isNull() )
      {
        // Gone for good: the key stands with nobody to pay for it, until a neighbour reports that same key again.
        m_relayRoutingTable.disownHintKey( envelope.originUuid() );
        m_networkStats.noteCardRowRefused();
        report_drop( RelayDrop::NoE2eKey, "its key is only gossip's, and the neighbour that reported it is no longer known" );
        return;
      }
      if( !mayMintFromCardsOf( hint_reporter_uuid ) )
      {
        m_networkStats.noteCardRowRefused();
        report_drop( RelayDrop::NoE2eKey, "its key is only gossip's, and the neighbour that reported it has made as many rows as it may" );
        return;
      }
    }
    QByteArray open_key;
    if( !mp_e2eIdentity || origin_e2e_key.isEmpty()
        || ( open_key = RelayEnvelopeKeys::openKeyFrom( *mp_e2eIdentity, origin_e2e_key ) ).isEmpty() )
    {
      report_drop( RelayDrop::NoE2eKey, "cannot decrypt it, no E2E key available for that peer" );
      return;
    }

    // The origin's direction and the header as received: a turned-round or rewritten envelope does not open.
    // The header from the bytes as received: a field a newer origin appended is authenticated, never dropped.
    wrapped_message_bytes = m_securityManager.decryptBufferWithKey( wrapped_message_bytes, open_key, RelayEnvelopePayload::associatedDataOf( message.data() ) );
    OPENSSL_cleanse( open_key.data(), static_cast<std::size_t>( open_key.size() ) );
    if( wrapped_message_bytes.isEmpty() )
    {
      // The pinned key does not open it: the origin may have a new one (a new installation under the same uuid) that
      // gossip or its identity has not brought here yet. Held the same way, tried once more at the next pin.
      // One released that still does not open goes back for the time it has left: the key that released it may be a junk report.
      if( holdRelayEnvelope( sender_user_id, message, envelope.originUuid(), "until another E2E key of it is pinned", released_held_at ) )
        return;
      report_drop( RelayDrop::Undecryptable, "failed to decrypt it with the pinned E2E key" );
      return;
    }

    // The sealed bytes are FrameCompression's: an encoding byte, then the Message raw or deflated.
    bool unpacked = false;
    wrapped_message_bytes = FrameCompression::unpack( wrapped_message_bytes, &unpacked );
    if( !unpacked )
    {
      report_drop( RelayDrop::Unpackable, "its opened bytes do not unpack (an encoding this build does not read, or over the size bound)" );
      return;
    }
    // **A blocked origin's stops at its open**: before its id is recorded,
    // its counter taken, a row made or its day stamped -- the choke point
    // would drop the inner message, but only after all of that.
    if( isUserBlocked( envelope.originUuid() ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "silently discarding a sealed Relay envelope from blocked" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) );
      return;
    }
    // **Opened once**: the id is authenticated now, so a copy replayed after the
    // deduplicator forgot it (a minute) is still known here for longer.
    if( !m_openedRelayEnvelopes.recordIfNew( QUuid::createUuidV5( envelope.originUuid(), envelope.envelopeId().toRfc4122() ) ) )
    {
      report_drop( RelayDrop::Replayed, "it was opened here already (a replay)" );
      return;
    }
    // **Its counter, authenticated with the header**: refused for ever once
    // taken, a restart included -- the memory of ids above forgets.
    if( acceptRelayReplayCounter( envelope.originUuid(), envelope.replayCounter() ) != RelayReplayWindow::Verdict::Accepted )
    {
      m_networkStats.noteRelayEnvelopeReplayedByCounter();
      report_drop( RelayDrop::ReplayedByCounter, "its replay counter is 0, taken already, or older than the window (a replay)" );
      return;
    }
    if( !known_origin.isValid() && !isInSightAcrossAHop( envelope.originUuid() ) )
    {
      // What it wraps would be dropped for sight further on, leaving a row with no name in the list.
      qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a sealed Relay envelope from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                         << "-- nobody here knows it and it is out of sight of our circles: no row made";
      m_networkStats.noteCardRowRefused();
      return;
    }
    origin_id = resolveOrMintUserId( envelope.originUuid() ); // opened with the key held for that uuid: on its row, or the hint this makes one of
    if( !hint_reporter_uuid.isNull() )
      noteRowMintedFromCard( envelope.originUuid(), hint_reporter_uuid );
    // Sealed with the key held for the origin: only a 6.x holding it could
    // -- yet a key the person has not confirmed proves no one. One they
    // confirmed proves its holder as a direct link does, so a 5.x colleague
    // confirmed with no link up loses the mark here, its messages off the bridge.
    if( !m_userManager.findUser( origin_id ).isE2eKeyChangeUnconfirmed() )
      noteNativeProof( origin_id );
  }
  else if( mp_e2eIdentity && known_origin.isValid() && !known_origin.e2ePublicKey().isEmpty() )
  {
    // **Its own card in clear, from an origin whose key is pinned here**
    // (onRelayMessageReceived() let nothing else through): it holds no key
    // of ours, or it would have sealed. Ours goes back; its card is not
    // taken, gossip's trust never replaces a pin.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << origin_id << "sent its own card in clear through a relay, its key pinned here -- ours goes back";
    sendOwnCardThroughRelay( origin_id );
    return;
  }

  bool inner_ok = false;
  Message::DecodeError inner_error = Message::DecodeError::None;
  qint32 inner_raw_type = 0;
  const Message inner_message = Message::fromByteArray( wrapped_message_bytes, &inner_ok, &inner_error, &inner_raw_type );

  if( origin_id == ID_INVALID )
  {
    if( isUserBlocked( envelope.originUuid() ) )
      return; // blocked: never a row, whatever its card says
    // In clear from an origin nobody here knows: nothing in it proves the
    // origin but the origin's own identity card, verified by the key it
    // carries -- gossip's trust, a key and not a person. That alone makes
    // a row; anything else would let a neighbour mint rows at will.
    if( !inner_ok || !carriesOwnCard( inner_message, envelope.originUuid(), true ) )
    {
      report_drop( RelayDrop::PlainCardRefused, "it came in clear from an origin nobody here knows, and its card is not signed by the key it carries" );
      return;
    }
    if( !isInSightAcrossAHop( envelope.originUuid() ) )
    {
      // The card would be dropped for sight further on, leaving a row with no name in the list.
      qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding the card in clear of" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) )
                         << "-- nobody here knows it and it is out of sight of our circles: no row made";
      m_networkStats.noteCardRowRefused();
      return;
    }
    const QUuid neighbour_uuid = m_userManager.findUser( sender_user_id ).privateUuid();
    if( !mayMintFromCardsOf( neighbour_uuid ) )
    {
      m_networkStats.noteCardRowRefused();
      report_drop( RelayDrop::PlainCardRefused, "it came in clear with its own card, but this neighbour's cards have made as many rows as they may" );
      return;
    }
    origin_id = resolveOrMintUserId( envelope.originUuid() );
    noteRowMintedFromCard( envelope.originUuid(), neighbour_uuid );
  }

  // A type this build does not know, from a newer origin: counted,
  // logged and answered like a direct one, never taken for a
  // malformed message.
  if( !inner_ok && inner_error == Message::DecodeError::TypeOutOfRange )
  {
    onUnsupportedMessageTypeReceived( origin_id, inner_raw_type );
    return;
  }

  if( !inner_ok )
  {
    report_drop( RelayDrop::MalformedInner, "the relayed message it wraps is malformed" );
    return;
  }

  if( inner_message.type() == Message::Type::Relay )
  {
    // Multi-hop relaying stacks by re-sending the same envelope with a
    // decremented hopCount() (see the forwarding branch below), never
    // by nesting one envelope inside another -- a nested one is a
    // protocol bug or a hostile peer either way, not worth recursively
    // unwrapping.
    if( m_malformedWarned.first( origin_id, Message::Type::Relay ) )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "dropping a relayed message that itself wraps another Relay envelope, originating from"
                           << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) ) << "-- further ones from it at debug level";
    else
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a relayed message that itself wraps another Relay envelope, originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) );
    return;
  }

  // "Please check X" travels only over the direct links that exist: a
  // relayed one is nobody's safe case, and its origin may be a peer we
  // never met -- dropped and counted, never acted on.
  if( inner_message.type() == Message::Type::PeerCheck )
  {
    m_networkStats.notePeerCheckReceived();
    m_networkStats.notePeerCheckIgnored( PeerCheckProtocol::IgnoreReason::NotDirect );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a relayed PeerCheck originating from" << qPrintable( envelope.originUuid().toString( QUuid::WithoutBraces ) );
    return;
  }

  // origin_id was minted (via resolveOrMintUserId(), above) if this
  // installation has never directly talked to the true originator
  // before -- entirely expected for a relayed message, unlike a
  // directly-received one. What it carries did not come over a link
  // with origin_id (isDeliveringRelayedMessage()).
  if( envelope.isE2eEncrypted() )
    stampActiveDayHeardThroughRelay( origin_id, inner_message.type() );

  const QScopedValueRollback<bool> relayed( m_deliveringRelayedMessage, true );
  const QScopedValueRollback<bool> plaintext( m_deliveringPlaintextRelay, !envelope.isE2eEncrypted() );
  onMessageReceived( origin_id, inner_message );

  // After the message, which may itself be the identity that makes the stamp current. Only from a sealed
  // envelope: one any hop could have written names an origin nobody vouched for.
  if( envelope.isE2eEncrypted() )
    requestIdentityThroughRelay( origin_id, envelope.originProfileVersion() );
  else if( !m_userManager.findUser( origin_id ).e2ePublicKey().isEmpty() )
    sendOwnCardThroughRelay( origin_id ); // its card was taken: it asked for ours, it holds none, or it would have sealed
}

bool Core::firstRelayDropFrom( VNumber neighbour, RelayDrop kind )
{
  const quint8 bit = static_cast<quint8>( 1u << static_cast<quint8>( kind ) );
  quint8& warned = m_relayDropsWarned[ neighbour ];
  const bool first = ( warned & bit ) == 0;
  warned |= bit;
  return first;
}

void Core::forgetRelayDropsOf( VNumber neighbour )
{
  if( !m_peerLinks.hasLinks( neighbour ) )
    m_relayDropsWarned.remove( neighbour );
}

quint64 Core::nextRelayReplayCounter( const QUuid& recipient_uuid )
{
  const auto persist_high = [ this ]()
  {
    if( !mp_settings )
      return;
    mp_settings->setValue( QLatin1String( c_relayReplayEpochSettingsKey ), m_relayReplayCounter->high() );
    syncSettings(); // before the envelope leaves: a crash must not let the next start go below it
  };

  if( !m_relayReplayCounter.has_value() )
  {
    bool persisted_ok = false;
    const quint32 persisted_high = mp_settings ? mp_settings->value( QLatin1String( c_relayReplayEpochSettingsKey ) ).toUInt( &persisted_ok ) : 0;
    m_relayReplayCounter.emplace( m_clockGuard.now().toSecsSinceEpoch(), persisted_ok ? persisted_high : 0 );
    persist_high();
  }

  bool high_moved = false;
  const quint64 counter = m_relayReplayCounter->next( recipient_uuid, &high_moved );
  if( high_moved )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the relay replay counter's sequence to" << qPrintable( recipient_uuid.toString( QUuid::WithoutBraces ) )
                      << "wrapped -- its high half moves on to" << m_relayReplayCounter->high();
    persist_high();
  }
  return counter;
}

RelayReplayWindow::Verdict Core::acceptRelayReplayCounter( const QUuid& origin_uuid, quint64 counter )
{
  const User origin = m_userManager.findUserByUuid( origin_uuid );
  auto window = m_relayReplayWindows.find( origin_uuid );
  if( window != m_relayReplayWindows.end() )
  {
    // A window started before the origin had a row (its key known by gossip only) takes the row's first pin as its own.
    QByteArray& window_key = m_relayReplayWindowKeys[ origin_uuid ];
    if( window_key.isEmpty() )
      window_key = origin.e2ePublicKey();
  }
  if( window != m_relayReplayWindows.end() && !origin.e2ePublicKey().isEmpty() && m_relayReplayWindowKeys.value( origin_uuid ) != origin.e2ePublicKey() )
  {
    // A new pinned key: the old one's counters say nothing about this one's.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the relay replay window of" << qPrintable( origin_uuid.toString( QUuid::WithoutBraces ) ) << "starts afresh under its new key";
    m_relayReplayWindows.erase( window );
    window = m_relayReplayWindows.end();
  }
  if( window == m_relayReplayWindows.end() )
  {
    window = m_relayReplayWindows.insert( origin_uuid, RelayReplayWindow( origin.relayReplayHighest() ) );
    m_relayReplayWindowKeys.insert( origin_uuid, origin.e2ePublicKey() );
  }

  const quint64 highest_before = window->highest();
  const RelayReplayWindow::Verdict verdict = window->accept( counter, m_gossipConfig.relayReplayWindowEnvelopes );
  if( verdict != RelayReplayWindow::Verdict::Accepted || window->highest() == highest_before )
    return verdict;

  m_relayReplayHighestDue.insert( origin_uuid );
  if( !m_relayReplayFlushArmed )
  {
    m_relayReplayFlushArmed = true;
    // **Nothing waits**: the end of this turn of the event loop, one write per origin however many opened.
    QMetaObject::invokeMethod( this, ThreadHandOff::wrap( [ this ]() { flushRelayReplayHighest(); } ), Qt::QueuedConnection );
  }
  return verdict;
}

void Core::flushRelayReplayHighest()
{
  m_relayReplayFlushArmed = false;
  const QSet<QUuid> due = std::exchange( m_relayReplayHighestDue, {} );
  for( const QUuid& origin_uuid : due )
  {
    User user = m_userManager.findUserByUuid( origin_uuid );
    const auto window = m_relayReplayWindows.constFind( origin_uuid );
    if( !user.isValid() || window == m_relayReplayWindows.constEnd() )
    {
      if( window != m_relayReplayWindows.constEnd() )
        m_relayReplayHighestDue.insert( origin_uuid ); // no row yet: written once it has one
      continue;
    }
    const QByteArray window_key = m_relayReplayWindowKeys.value( origin_uuid );
    if( window->highest() <= user.relayReplayHighest() || ( !window_key.isEmpty() && window_key != user.e2ePublicKey() ) )
      continue; // nothing new, or the key changed since: that window is the old key's
    user.setRelayReplayHighest( window->highest() );
    m_userManager.setUser( user );
    emit userSaveRequested( user.id() );
  }
}

bool Core::holdRelayEnvelope( VNumber sender_user_id, const Message& message, const QUuid& origin_uuid, const char* until, qint64 held_at_msecs )
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  if( held_at_msecs >= 0 && now_msecs - held_at_msecs >= m_outboxConfig.relayHeldEnvelopeMsecs )
    return false; // its time is up
  int dropped = 0;
  const OutboxConfig& config = m_outboxConfig;
  const RelayEnvelopeHold::Limits limits{ config.relayHeldEnvelopesMax, config.relayHeldEnvelopesPerOrigin,
                                          config.relayHeldEnvelopesPerNeighbour, config.relayHeldEnvelopeBytes,
                                          config.relayHeldEnvelopeBytesPerNeighbour };
  if( !m_relayEnvelopeHold.hold( origin_uuid, sender_user_id, message, held_at_msecs >= 0 ? held_at_msecs : now_msecs, limits, &dropped ) )
    return false;

  m_networkStats.noteRelayEnvelopeHeld();
  for( int i = 0; i < dropped; ++i )
    m_networkStats.noteRelayEnvelopeExpired();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "holding a Relay envelope originating from" << qPrintable( origin_uuid.toString( QUuid::WithoutBraces ) )
                     << until << "--" << m_relayEnvelopeHold.size() << "held";
  return true;
}

void Core::stampActiveDayHeardThroughRelay( VNumber origin_id, Message::Type inner_type )
{
  switch( inner_type )
  {
  case Message::Type::ChatMessage:
  case Message::Type::ChatMessageReceipt:
  case Message::Type::ChatMessageRead:
  case Message::Type::ChatMessageReaction:
  case Message::Type::ChatMessageEdit:
  case Message::Type::ChatMessageDelete:
  case Message::Type::ChatMessageChangeAck:
  case Message::Type::ChatPollVote:
  case Message::Type::ChatPollClose:
    break;
  default:
    return; // not something the origin did: a request, a notice, its view of the network
  }

  User user = m_userManager.findUser( origin_id );
  if( !user.isValid() || origin_id == ID_LOCAL_USER || user.lastSeenActiveDay() == m_activeDayCalendar.today() )
    return;

  user.setLastSeenActiveDay( m_activeDayCalendar.today() );
  m_userManager.setUser( user );
  emit userUpdated( origin_id ); // persists it, as the direct stamps do
}

void Core::releaseHeldRelayEnvelopes( VNumber origin_id )
{
  releaseHeldRelayEnvelopesOf( m_userManager.findUser( origin_id ).privateUuid() );
}

void Core::releaseHeldRelayEnvelopesOf( const QUuid& origin_uuid )
{
  const QList<RelayEnvelopeHold::Entry> held = m_relayEnvelopeHold.take( origin_uuid );
  if( held.isEmpty() )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the E2E key of" << qPrintable( origin_uuid.toString( QUuid::WithoutBraces ) ) << "is here -- opening its" << held.size() << "held Relay envelope(s)";
  for( const RelayEnvelopeHold::Entry& entry : held )
  {
    bool ok = false;
    const RelayEnvelopePayload envelope = RelayEnvelopePayload::fromByteArray( entry.message.data(), &ok );
    if( !ok )
      continue; // it decoded when it was held: cannot happen
    m_networkStats.noteRelayEnvelopeReleased();
    deliverRelayEnvelopeHere( entry.viaUserId, entry.message, envelope, entry.heldAtMsecs );
  }
}

void Core::sendRelayRefusal( VNumber to_user_id, const QUuid& envelope_id, RelayRefusalPayload::Reason reason )
{
  if( envelope_id.isNull() || to_user_id == ID_INVALID )
    return;

  if( reason != RelayRefusalPayload::Reason::RelayDisabled && withholdsRelayRefusalFrom( to_user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no RelayRefusal to user id" << to_user_id << "-- not a relay contact, relaying for contacts only";
    return;
  }

  post( to_user_id, Message( Message::Type::RelayRefusal, RelayRefusalPayload( envelope_id, reason ).toByteArray() ), SmartOutbox::Kind::Fresh );
}

bool Core::withholdsRelayRefusalFrom( VNumber to_user_id ) const
{
  return m_userManager.localUser().preferences().relayMode() == UserPreferences::RelayMode::ContactsOnly && !isNetworkMate( to_user_id );
}

void Core::onRelayRefusalReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const RelayRefusalPayload payload = RelayRefusalPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const std::optional<RelayEnvelopeTracker::Entry> entry = m_relayEnvelopeTracker.takeIfHandedTo( payload.envelopeId(), sender_user_id );
  if( !entry )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a RelayRefusal from user id" << sender_user_id
                       << "-- unknown, expired, or not an envelope handed to that peer";
    return;
  }

  m_relayRoutingTable.recordDeliveryFailed( entry->finalRecipientUuid, sender_user_id );

  if( !entry->originatedHere() )
  {
    // The refusal as received, never rebuilt from what this build reads
    // of it: a pass-through. Withheld as ours are: it would say we forwarded.
    if( withholdsRelayRefusalFrom( entry->previousHopId ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not passing a RelayRefusal back to user id" << entry->previousHopId << "-- not a relay contact, relaying for contacts only";
      return;
    }
    qCDebug( lcCore ) << qPrintable( objectName() ) << "passing a RelayRefusal from user id" << sender_user_id << "back to user id" << entry->previousHopId;
    // **As received while small**: a later build's fields pass through;
    // one over c_maxPassedBackRefusalBytes is rebuilt from what this build
    // reads of it, so a hop is never a mirror of a big frame at 1:1.
    const QByteArray passed_back = message.data().size() <= c_maxPassedBackRefusalBytes
                                     ? message.data()
                                     : RelayRefusalPayload( payload.envelopeId(), payload.reason() ).toByteArray();
    post( entry->previousHopId, Message( Message::Type::RelayRefusal, passed_back ), SmartOutbox::Kind::Fresh );
    return;
  }

  const bool recipient_online = m_userManager.findUser( entry->finalRecipientId ).status() == User::Online;
  const VNumber alternative_hop_id = usableRelayHopFor( entry->finalRecipientId );
  if( recipient_online || ( alternative_hop_id != ID_INVALID && alternative_hop_id != sender_user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "refused to relay to user id" << entry->finalRecipientId << "-- re-queuing through another route";
    post( entry->finalRecipientId, entry->innerMessage, SmartOutbox::Kind::Backlog );
    return;
  }

  if( payload.reason() == RelayRefusalPayload::Reason::RateLimited && retrySoonAfterRateLimitedRefusal( entry->finalRecipientId, entry->innerMessage, sender_user_id ) )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "refused to relay to user id" << entry->finalRecipientId
                     << "-- no other route right now, leaving it to the ack retry";
}

void Core::onGossipMessageReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const GossipPayload payload = GossipPayload::fromByteArray( message.data(), &ok );

  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // Only a reporter that announced relaying becomes a candidate hop. **Its
  // preferences on their way count as relaying**: they come behind the
  // link's exchange, and this gossip may overtake them, read against the
  // relay mode its row had when we last met -- for as long as the wait for
  // them lasts (the held peer's), never longer. Recording it is optimistic and
  // costs nothing: a hop is used only while its preferences say it relays
  // (isRelayingHop()), and preferences saying Off take every candidate
  // through it away. The reported addresses are still worth a direct
  // attempt either way.
  const qint64 preferences_due_by = m_peerPreferencesOnTheirWay.value( sender_user_id, -1 );
  const bool reporter_relays = m_userManager.findUser( sender_user_id ).preferences().relayMode() != UserPreferences::RelayMode::Off
                               || m_monotonicClock.elapsed() < preferences_due_by;
  QList<QUuid> known_only_by_gossip; // asked of the reporter, below: its card gives them their names
  QList<QUuid> sight_told; // whose far verdict their own list just changed
  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  const QUuid sender_uuid = m_userManager.findUser( sender_user_id ).privateUuid();
  const bool reporter_may_mint = mayMintFromCardsOf( sender_uuid );

  m_farSight.setMax( m_gossipConfig.hintsMax );
  for( const GossipEntry& entry : payload.entries() )
  {
    if( entry.withdrawn )
    {
      forgetRelayRoute( entry.userUuid, sender_user_id );
      continue;
    }

    if( entry.userUuid.isNull() || entry.userUuid == local_uuid || entry.userUuid == sender_uuid )
      continue; // never worth a direct attempt at ourselves or back at the reporter

    // **Gossip never makes a row**: a uuid is one neighbour's word, and any
    // neighbour could write thousands. Someone with no row stays a hint in
    // memory, routes and first key included, until something proves them.
    const User known_user = m_userManager.findUserByUuid( entry.userUuid );

    // Judged by its own list, never by the hop: only a subject in our sight
    // is worth a hint or a card. A linked one is judged by its link instead.
    bool far_in_sight = true;
    if( !( known_user.isValid() && m_peerLinks.hasLinks( known_user.id() ) ) )
    {
      const QByteArray key = farSubjectKey( known_user, entry.userUuid, entry.e2ePublicKey );
      far_in_sight = isFarListInSight( entry.userUuid, entry.subjectTokens, key );
      const std::optional<bool> before = m_farSight.note( { entry.userUuid, entry.subjectTokens, key, sender_user_id, entry.address, far_in_sight } );
      if( before.value_or( true ) != far_in_sight )
        sight_told.append( entry.userUuid );
      if( known_user.isValid() )
        noteFarListAfterLinkWord( known_user.id(), entry.subjectTokens, far_in_sight );
    }

    if( known_user.isValid() )
    {
      // Fast-path cached key -- same governing rule as a direct
      // UserIdentity exchange, see applyE2EIdentityUpdate()'s own
      // doc comment.
      if( !entry.e2ePublicKey.isEmpty() )
        applyE2EIdentityUpdate( known_user.id(), entry.e2ePublicKey, Core::TrustSource::NetworkGossip );

      const User entry_user = m_userManager.findUser( known_user.id() );
      if( entry_user.status() == User::Online )
        continue; // already reachable somehow -- nothing to do
      if( isKnownOnlyByGossip( entry_user ) && far_in_sight )
        known_only_by_gossip.append( entry.userUuid );
    }
    else if( reporter_relays && far_in_sight )
    {
      switch( m_relayRoutingTable.noteHint( entry.userUuid, sender_user_id, entry.e2ePublicKey ) )
      {
      case GossipHintTable::KeyReport::Stored:
        releaseHeldRelayEnvelopesOf( entry.userUuid ); // what it sealed to us before its key was here can be opened now
        break;
      case GossipHintTable::KeyReport::Disagrees:
        m_networkStats.noteGossipHintKeyDisagreement();
        break;
      case GossipHintTable::KeyReport::None:
        break;
      }
      if( reporter_may_mint )
        known_only_by_gossip.append( entry.userUuid );
    }

    // The fact, not the decision: SmartDialer drops, holds or dials it
    // (a Good prefix, an unknown prefix's probe, the address's backoff).
    if( isShareableAddress( entry.address ) )
    {
      if( known_user.isValid() || ( reporter_relays && far_in_sight ) )
        m_relayRoutingTable.noteLastAddress( entry.userUuid, entry.address );
      if( isKnownOutOfSight( entry.userUuid ) )
        m_networkStats.noteDialWithheldOutOfSight(); // its own Announce, or its last link, said so
      else
        emit directConnectRequested( entry.address, DialReason::Gossip, entry.userUuid );
    }

    // Recorded optimistically, alongside the attempt above rather than only
    // once it is confirmed to have failed -- see this method's own doc
    // comment on why no failure signal is consulted here.
    // A known row's route is noted even out of our sight: the way is judged
    // at use (usableRelayHopFor(), reportedRelayHopFor()), so our circles
    // changing opens it at once. A stranger out of sight leaves no trace.
    if( reporter_relays && ( known_user.isValid() || far_in_sight ) )
      m_relayRoutingTable.addCandidate( entry.userUuid, sender_user_id );
  }

  for( int evicted = m_relayRoutingTable.evictHintsOver( m_gossipConfig.hintsMax ); evicted > 0; --evicted )
    m_networkStats.noteGossipHintEvicted();

  if( !sight_told.isEmpty() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "listed" << sight_told.size() << "peer(s) whose own list changed our verdict on them";
    // **Nothing withdrawn here**: a far list is a hop's unsigned word, and a copy withdrawn never comes back.
    for( const QUuid& uuid : std::as_const( sight_told ) )
    {
      if( const User told_user = m_userManager.findUserByUuid( uuid ); told_user.isValid() )
        emit userUpdated( told_user.id() );
    }
  }

  requestIdentityCardsFrom( sender_user_id, known_only_by_gossip );

  // After every entry has been applied, never before: the removal below
  // must not drop a candidate this very list has just (re)announced.
  if( payload.isFullList() )
  {
    applyAuthoritativePeerList( sender_user_id, payload );
    return;
  }

  applyPeerListEventsToRememberedList( sender_user_id, payload );

  // Gossip is still moving somewhere on this LAN -- see
  // m_gossipEventReceivedAtMsecs.
  m_gossipEventReceivedAtMsecs = m_monotonicClock.elapsed();

  // And this sender's own list has just changed, so whatever digest we
  // hold from it describes a world that no longer exists. **Dropped, not
  // aged**: a digest known to be out of date is not evidence after
  // maxMismatchWaitMsecs any more than at once, and letting the backstop
  // override it would turn every early pair of a ramp longer than that
  // into a list, the requests climbing with the ramp. The sender's next
  // digest, owed or periodic, starts a fresh entry with a clock of its
  // own; the backstop keeps its own single meaning, our set never
  // settling with a digest we have no reason to distrust.
  m_pendingPeerListDigests.remove( sender_user_id );
}

void Core::applyAuthoritativePeerList( VNumber sender_user_id, const GossipPayload& payload )
{
  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  const QUuid sender_uuid = m_userManager.findUser( sender_user_id ).privateUuid();

  // The list asked for has come: whatever waited on it is judged again on
  // the next tick, against the routes it brings (checkPendingPeerListDigests()).
  m_outstandingPeerListRequests.remove( sender_user_id );
  m_peerListRequestsUnanswered.remove( sender_user_id ); // it answers again: its next request holds the others as any

  RememberedPeerList remembered;
  remembered.receivedAtMsecs = m_monotonicClock.elapsed();
  for( const GossipEntry& entry : payload.entries() )
  {
    if( entry.withdrawn || entry.userUuid.isNull() || entry.userUuid == local_uuid || entry.userUuid == sender_uuid )
      continue;

    if( !remembered.uuids.contains( entry.userUuid ) )
    {
      remembered.uuids.insert( entry.userUuid );
      remembered.digest.addUuid( entry.userUuid );
    }
  }

  for( const QUuid& routed_uuid : m_relayRoutingTable.usersReachableVia( sender_user_id ) )
  {
    if( remembered.uuids.contains( routed_uuid ) )
      continue;

    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "no longer reaches" << qPrintable( routed_uuid.toString( QUuid::WithoutBraces ) )
                       << "-- dropping it as a relay candidate, its authoritative peer list does not name it";
    forgetRelayRoute( routed_uuid, sender_user_id );
  }

  m_rememberedPeerLists.insert( sender_user_id, remembered );
}

void Core::forgetRelayRoute( const QUuid& user_uuid, VNumber hop_id )
{
  askForCardsAfterRecharge( m_relayRoutingTable.removeCandidate( user_uuid, hop_id ) );
}

void Core::forgetRelayRoutesVia( VNumber hop_id )
{
  askForCardsAfterRecharge( m_relayRoutingTable.removeCandidatesVia( hop_id ) );
}

void Core::askForCardsAfterRecharge( const RelayRoutingTable::Recharges& recharges )
{
  for( auto it = recharges.constBegin(); it != recharges.constEnd(); ++it )
  {
    if( !mayMintFromCardsOf( m_userManager.findUser( it.key() ).privateUuid() ) )
      continue;

    // What was asked of a hop no longer a route would only wait out its time.
    for( const QUuid& user_uuid : it.value() )
    {
      const auto asked = m_identityCardsAsked.constFind( user_uuid );
      if( asked != m_identityCardsAsked.constEnd() && asked.value().askedOf != it.key() )
        m_identityCardsAsked.erase( asked );
    }
    requestIdentityCardsFrom( it.key(), it.value() );
  }
}

void Core::applyPeerListEventsToRememberedList( VNumber sender_user_id, const GossipPayload& payload )
{
  const auto remembered = m_rememberedPeerLists.find( sender_user_id );
  if( remembered == m_rememberedPeerLists.end() )
    return; // no full list from this sender was ever held: nothing to keep current

  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  const QUuid sender_uuid = m_userManager.findUser( sender_user_id ).privateUuid();

  for( const GossipEntry& entry : payload.entries() )
  {
    if( entry.userUuid.isNull() || entry.userUuid == local_uuid || entry.userUuid == sender_uuid )
      continue;

    if( entry.withdrawn )
    {
      if( remembered->uuids.remove( entry.userUuid ) )
        remembered->digest.removeUuid( entry.userUuid );
    }
    else if( !remembered->uuids.contains( entry.userUuid ) )
    {
      remembered->uuids.insert( entry.userUuid );
      remembered->digest.addUuid( entry.userUuid );
    }
  }
}

Core::PeerListBaseDigest Core::peerListBaseDigest() const
{
  PeerListBaseDigest base;
  for( const GossipEntry& entry : peerListEntriesFor( ID_INVALID ) )
  {
    if( base.uuids.contains( entry.userUuid ) )
      continue;

    base.uuids.insert( entry.userUuid );
    base.digest.addUuid( entry.userUuid );
  }

  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  for( const QUuid& routed_uuid : m_relayRoutingTable.routedUsers() )
  {
    if( !routed_uuid.isNull() && routed_uuid != local_uuid && !base.uuids.contains( routed_uuid ) )
      base.routedUuids.insert( routed_uuid );
  }
  return base;
}

PeerListDigestPayload Core::expectedPeerListDigestFrom( VNumber sender_id, const PeerListBaseDigest& base ) const
{
  PeerListDigestPayload expected = base.digest;

  // The sender's own list never names the receiver of it, so ours must
  // not name the sender either.
  const QUuid sender_uuid = m_userManager.findUser( sender_id ).privateUuid();
  if( base.uuids.contains( sender_uuid ) )
    expected.removeUuid( sender_uuid );

  // Whatever only that sender reaches: already in its list, not in ours.
  for( const QUuid& routed_uuid : m_relayRoutingTable.usersReachableVia( sender_id ) )
  {
    if( routed_uuid.isNull() || routed_uuid == sender_uuid || base.uuids.contains( routed_uuid ) )
      continue;

    expected.addUuid( routed_uuid );
  }

  return expected;
}

bool Core::peerListDigestIsAcceptable( VNumber sender_id, const PeerListDigestPayload& digest, const PeerListBaseDigest& base ) const
{
  PeerListDigestPayload expected = expectedPeerListDigestFrom( sender_id, base );
  if( digest == expected )
    return true;

  if( !base.routedUuids.isEmpty() )
  {
    // The narrow expectation already holds the sender's own routes; the
    // rest go in now. XOR: each uuid added exactly once, never the sender.
    QSet<QUuid> via_sender;
    for( const QUuid& routed_uuid : m_relayRoutingTable.usersReachableVia( sender_id ) )
      via_sender.insert( routed_uuid );
    const QUuid sender_uuid = m_userManager.findUser( sender_id ).privateUuid();
    bool widened = false;
    for( const QUuid& routed_uuid : base.routedUuids )
    {
      if( routed_uuid == sender_uuid || via_sender.contains( routed_uuid ) )
        continue;
      expected.addUuid( routed_uuid );
      widened = true;
    }
    if( widened && digest == expected )
      return true;
  }

  const auto remembered = m_rememberedPeerLists.constFind( sender_id );
  return remembered != m_rememberedPeerLists.constEnd() && digest == remembered->digest;
}

void Core::onPeerListDigestReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const PeerListDigestPayload digest = PeerListDigestPayload::fromByteArray( message.data(), &ok );

  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // Recorded, never judged here -- see this method's own doc comment on
  // why the whole decision lives in checkPendingPeerListDigests().
  PendingPeerListDigest& pending = m_pendingPeerListDigests[ sender_user_id ];
  if( pending.firstSeenAtMsecs == 0 )
    pending.firstSeenAtMsecs = m_monotonicClock.elapsed();
  pending.digest = digest;
}

void Core::onPeerListRequestReceived( VNumber sender_user_id )
{
  if( !isInGossipCircle( sender_user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a PeerListRequest from user id" << sender_user_id << "-- not in our gossip circle";
    return;
  }
  const qint64 now_msecs = m_monotonicClock.elapsed();

  // A "never answered" sentinel value would have to be smaller than any
  // real stamp and still safe to subtract from: absence of the key is
  // both, and says the same thing without arithmetic.
  const auto answered_at = m_peerListAnswerSentAtMsecs.constFind( sender_user_id );
  if( answered_at != m_peerListAnswerSentAtMsecs.constEnd() && now_msecs - *answered_at < m_gossipConfig.minMsecsBetweenListAnswers )
  {
    // Ignored, not refused, and the connection stays open: a peer asking
    // in a loop costs us one list per minMsecsBetweenListAnswers and
    // nothing else.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a PeerListRequest from user id" << sender_user_id
                       << "-- it was already answered" << ( now_msecs - *answered_at ) << "ms ago";
    return;
  }

  m_peerListAnswerSentAtMsecs.insert( sender_user_id, now_msecs );
  m_ticksSinceGossipDigest[ sender_user_id ] = 0; // the whole list is going out: its periodic digest can wait another cycle
  sendPeerListTo( sender_user_id );

  // **Not left to the tick's round robin.** The peer asking is almost
  // always one that has just arrived, and the node answering has just
  // queued "somebody joined" for each of its other peers -- so the list
  // would wait its turn behind them at OutboxConfig::maxUsersDrainedPerTick
  // recipients a tick: on average N / 5 / 2 ticks with N recipients
  // pending, seconds in a large mesh before a newcomer learns who is
  // there. The whole queue for this one peer goes out, in order, so an
  // older event can never arrive after the newer list.
  drainOutboxFor( sender_user_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "asked for the peer list -- sending it in full";
}

void Core::checkPendingPeerListDigests( qint64 now_msecs )
{
  if( m_pendingPeerListDigests.isEmpty() )
    return;

  // A list asked for in an earlier tick is on its way, and the
  // disagreements held here are most likely about what it brings. Judged
  // after it, never beside it.
  if( hasOutstandingPeerListRequest( now_msecs ) )
    return;

  const bool quiet = areGossipViewsQuiet();

  // Built at most once per tick, and only when some peer actually reaches
  // the comparison -- a tick where nothing can come due costs nothing.
  std::optional<PeerListBaseDigest> base;
  int requested = 0;

  for( auto it = m_pendingPeerListDigests.begin(); it != m_pendingPeerListDigests.end(); )
  {
    if( requested >= m_gossipConfig.maxRequestsPerTick )
      break; // the rest keep waiting; a later tick picks them up

    // Both checks before the comparison itself, which is the only part
    // that costs anything per peer.
    //
    // Everything still held here is a digest nothing has contradicted --
    // one the sender has made obsolete is dropped the moment its event
    // arrives, never aged into a request (see onGossipMessageReceived()).
    // So the only question left is whether the views have settled, and
    // maxMismatchWaitMsecs is the one backstop for a set of ours that
    // never does.
    const bool waited_long_enough = now_msecs - it.value().firstSeenAtMsecs >= m_gossipConfig.maxMismatchWaitMsecs;
    if( !quiet && !waited_long_enough )
    {
      ++it;
      continue;
    }

    const auto asked_at = m_peerListRequestSentAtMsecs.constFind( it.key() );
    if( ( asked_at != m_peerListRequestSentAtMsecs.constEnd() && now_msecs - *asked_at < m_gossipConfig.minMsecsBetweenRequests )
        || !mayAskForPeerList( it.key(), now_msecs ) )
    {
      ++it;
      continue;
    }

    if( !base.has_value() )
      base = peerListBaseDigest();

    if( peerListDigestIsAcceptable( it.key(), it.value().digest, *base ) )
    {
      // The join or the leave that was in flight has arrived meanwhile:
      // this is what makes a newcomer's first minute free.
      it = m_pendingPeerListDigests.erase( it );
      continue;
    }

    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << it.key() << "reports" << it.value().digest.entryCount()
                       << "peers, which matches neither what we expect of it nor its last full list -- asking for the list";
    m_peerListRequestSentAtMsecs.insert( it.key(), now_msecs );
    postPeerListRequest( it.key(), now_msecs );
    ++requested;

    it = m_pendingPeerListDigests.erase( it );
  }
}

void Core::forgetPeerListGossipState( VNumber user_id )
{
  m_ticksSinceGossipDigest.remove( user_id );
  m_joinEventsAwaitingIdentity.remove( user_id );
  m_peerListDigestSetVersions.remove( user_id );
  m_rememberedPeerLists.remove( user_id );
  m_pendingPeerListDigests.remove( user_id );
  m_peerListRequestSentAtMsecs.remove( user_id );
  m_peerListAnswerSentAtMsecs.remove( user_id );
  m_outstandingPeerListRequests.remove( user_id );
  m_peerListRequestsUnanswered.remove( user_id );
  m_identityCardsAnswered.remove( user_id );
  m_avatarAnsweredAt.remove( user_id );
}

bool Core::hasOutstandingPeerListRequest( qint64 now_msecs )
{
  m_outstandingPeerListRequests.removeIf( [ this, now_msecs ]( const QHash<VNumber, OutstandingPeerListRequest>::iterator& it )
  {
    if( now_msecs - it.value().sentAtMsecs < m_gossipConfig.maxMismatchWaitMsecs )
      return false;
    m_peerListRequestsUnanswered.insert( it.key() ); // its answer is not coming: it holds nobody until it sends a list
    return true;
  } );
  // Only one sent before the tick running now: this tick's own requests
  // are the ones maxRequestsPerTick already bounds.
  for( auto it = m_outstandingPeerListRequests.cbegin(); it != m_outstandingPeerListRequests.cend(); ++it )
  {
    if( it.value().tickSerial < m_gossipTickSerial && !m_peerListRequestsUnanswered.contains( it.key() ) )
      return true;
  }
  return false;
}

bool Core::mayAskForPeerList( VNumber peer_id, qint64 now_msecs ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( peer_id ) )
    return false; // the bridge drops a PeerListRequest: its answer would never come, and would hold the digest path
#endif
  if( m_outstandingPeerListRequests.contains( peer_id ) )
    return false;
  // A stranger answers no request: one left outstanding would hold the
  // digest path. **Deliberately a peer that declares itself a Relay is
  // asked anyway**: a public relay sends its digest to everyone and
  // answers whoever asks, and a client that never asked would learn no
  // route through it. Asking reveals nothing; the class it declares never
  // makes this node share anything with it (isInGossipCircle()).
  if( !isInGossipCircle( peer_id ) )
  {
    const User peer = m_userManager.findUser( peer_id );
    if( !peer.isValid() || peer.preferences().nodeClass() != NodeClass::Relay || isUserBlocked( peer.privateUuid() ) )
      return false;
  }

  const auto remembered = m_rememberedPeerLists.constFind( peer_id );
  return remembered == m_rememberedPeerLists.constEnd() || now_msecs - remembered->receivedAtMsecs >= m_gossipConfig.minMsecsBetweenListAnswers;
}

void Core::postPeerListRequest( VNumber peer_id, qint64 now_msecs )
{
  m_outstandingPeerListRequests.insert( peer_id, OutstandingPeerListRequest{ now_msecs, m_gossipTickSerial } );
  post( peer_id, Message( Message::Type::PeerListRequest ), SmartOutbox::Kind::Fresh );
}

void Core::onBluetoothPeerConnected( VNumber user_id )
{
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  const SightPeer peer{ user_id, arrivingKeyOf( user_id, true ) };
  if( m_pendingSight.contains( peer ) )
  {
    m_pendingSight.noteBluetoothArrival( peer );
    awaitSight( peer );
    return;
  }

  runBluetoothPeerConnected( user_id, false );
}

void Core::runBluetoothPeerConnected( VNumber user_id, bool declaration_sent )
{
  handleTransportUp( user_id, m_bluetoothReachableUsers, declaration_sent );

  // The reconnect's file-transfer scan, as onPeerConnected() runs it: a
  // peer back over Bluetooth only still resumes its small downloads and
  // gets its final acks again. A network link already ran it.
  const User connected_user = m_userManager.findUser( user_id );
  if( connected_user.isValid() && !m_networkReachableUsers.contains( user_id ) )
    emit fileTransferActiveRowsForPeerRequested( user_id, connected_user.privateUuid() );
}

void Core::handleTransportUp( VNumber user_id, QSet<VNumber>& reachable_users, bool declaration_sent )
{
  const bool was_reachable = m_networkReachableUsers.contains( user_id ) || m_bluetoothReachableUsers.contains( user_id );
  const qsizetype network_reachable_before = m_networkReachableUsers.size();
  reachable_users.insert( user_id );

  // The quiet signal the digest reads -- keyed off the network set
  // really having grown, so a second transport to an already-reachable
  // peer is not a change.
  if( m_networkReachableUsers.size() != network_reachable_before )
  {
    m_reachablePeerSetChangedAtMsecs = m_monotonicClock.elapsed();
    ++m_reachablePeerSetVersion;

    // Before the early return below, like the stamps above and for the
    // same reason: this is about the network set having grown, not about
    // which transport brought the peer in.
    if( network_reachable_before == 0 )
      m_bootstrapPeerListRequestsSent = 0; // we had nobody: whatever this node once knew, it is starting over

    // Queued, not delivered on the spot like the answer to a request
    // (onPeerListRequestReceived()): this peer is the *first* thing in
    // our own outbox at this moment, so the next tick sends it anyway --
    // where the answering node is one whose queue is already full of the
    // join it is announcing to everybody else.
    sendBootstrapPeerListRequestTo( user_id );
  }

  if( was_reachable )
    return; // already reachable over the other transport -- see onPeerConnected()'s own comment

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;
  m_farSight.forget( user.privateUuid() ); // linked: its declaration speaks for it now

  // The only place a peer becomes Online, as handleTransportDown() is the
  // only place it goes Offline: both follow the reachability sets going
  // from empty to non-empty and back. Setting it at identity resolution
  // instead let a duplicate-connection burst (resolve B, close A, announce
  // B) leave a reachable peer Offline with its outbox never drained.
  user.setStatus( User::Online );
  m_userManager.setUser( user );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "peer online:" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                     << "(id" << user_id << ")";

  // **Direct, then the outbox**: what must lead on this link -- our
  // declaration, the preferences' exchange, the Announce binding, our
  // presence -- goes on it at once (sendToReachablePeer()); the requests
  // and the group digest wait in the outbox for the tick. **Our
  // declaration first, our preferences only now**: a peer held until
  // judged had the declaration on its first link, and is accepted here; a
  // peer not held gets both, the declaration at once.
  if( !declaration_sent )
    sendSightDeclaration( SightPeer{ user_id, sightKeyOf( user ) } );
  offerPreferences( user_id ); // its digest of ours decides whether they go whole

  // Our Announce ids, before the requests: its own binding, coming the same way, tells it our stamps.
  postAnnounceBinding( user_id );

  // Same outbox, right after preferences -- a known peer's once its binding tells its versions.
  postIdentityRequestsWhenBound( user );
  // Our presence, and the peer's kept from before this link-up: both read nothing the other link-up messages bring.
  tellPresenceAtLinkUp( user_id );
  applyWaitingPresence( user_id );

  // One-tick stagger: deciding whether this peer is owed a
  // ChatMessageReadRequest needs a database round trip (chat messages are
  // never resident), so it can't be answered here synchronously the way
  // the announcements above can -- see Core::readCursorCheckRequested()'s
  // own doc comment.
  m_pendingReadCursorChecks.append( user_id );

  // A line written into the link that went before this one is still Sent,
  // never acknowledged: resent at the next tick, as a lost link with others
  // left does (failOverToRemainingLinks()), not at the ordinary retry's
  // interval. **Deliberately every such row**: the receiver drops a
  // duplicate by its uuid, and the interval would resend it anyway.
  const int retried_chat_messages = scheduleChatMessageRetriesAtNextTick( user_id );
  if( retried_chat_messages > 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is back -- retrying" << retried_chat_messages
                       << "unacknowledged chat message(s) at the next tick";

  // user's own UserPreferences may already be known from a previous
  // session with this peer (see UserManager::setUser() -- a returning
  // peer's stored fields survive across connect/disconnect within this
  // process's lifetime); a never-before-seen peer defaults to "opted in",
  // matching the legacy codebase's unconditional broadcast until this peer's
  // own announcement (see onMessageReceived()) says otherwise.
  updateDefaultGroupMembership( user );

  // The digest of every CustomGroup user_id is already a member of --
  // same outbox, right alongside the announcements above. What differs is
  // asked for and answered with the snapshot: see GroupManager's own class
  // comment on how a reconnecting peer's stale view self-heals this way.
  // **Its digest on this link is always checked**: the minute's gate is
  // per link too, since a reconnect is when its digest is the only repair
  // of a change pushed while it was away.
  m_groupAskedAtMsecs.remove( user_id );
  postGroupResync( user_id );

  onUserConnectedForGroupRules( user_id );
  emit userConnected( user_id );
}

void Core::postIdentityRequest( const User& user )
{
  // wantsSigningKey only while none is pinned for this peer: the flag is
  // the rate control.
  const UserIdentityRequestPayload identity_request( user.isE2eKeyChangePending() ? QDateTime() : user.profile().lastModified(), user.signingPublicKey().isEmpty() );
  post( user.id(), Message( Message::Type::UserIdentityRequest, identity_request.toByteArray() ), SmartOutbox::Kind::Backlog );
}

void Core::postIdentityRequestsWhenBound( const User& user )
{
  const bool is_known = user.profile().lastModified().isValid() || user.avatar().lastModified().isValid();
  // Heard in broadcast with a binding's stamps: its own Announce already tells, nothing to wait for.
  const bool is_told = m_heardInBroadcast.contains( user.id() ) && m_announceBindings.hasStamps( user.privateUuid() );
  if( !is_known || is_told || user.signingPublicKey().isEmpty() || m_announceConfig.identityWaitMsecs <= 0 )
  {
    postIdentityRequests( user ); // nothing to spare, or nothing to learn: a new person's name and picture come now
    return;
  }
  m_identityRequestsAwaitingBinding.insert( user.id(), m_monotonicClock.elapsed() + m_announceConfig.identityWaitMsecs );
}

void Core::askIdentityRequestsPastTheirWait()
{
  if( m_identityRequestsAwaitingBinding.isEmpty() )
    return;
  const qint64 now_msecs = m_monotonicClock.elapsed();
  for( auto it = m_identityRequestsAwaitingBinding.begin(); it != m_identityRequestsAwaitingBinding.end(); )
  {
    if( !m_peerLinks.hasLinks( it.key() ) )
    {
      it = m_identityRequestsAwaitingBinding.erase( it ); // its link closed first: nothing to ask on
      continue;
    }
    if( it.value() > now_msecs )
    {
      ++it;
      continue;
    }
    const VNumber user_id = it.key();
    it = m_identityRequestsAwaitingBinding.erase( it );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no binding from user id" << user_id << "within" << m_announceConfig.identityWaitMsecs << "ms -- asking as at any link-up";
    postIdentityRequests( m_userManager.findUser( user_id ) );
  }
}

void Core::postIdentityRequests( const User& user, bool bound_now )
{
  // Every responder answers only a version newer than the one we name,
  // so a request naming the version the peer's own binding said it has
  // can only come back empty. Skipped then -- **never while its signing
  // key is not pinned** (the request asks for it) and never an identity
  // request with an E2E change pending (that one names no version on
  // purpose). **Only while heard**: a peer gone out of broadcast range
  // may have changed since its last binding, and nothing else would ask.
  const bool is_signing_key_pinned = !user.signingPublicKey().isEmpty();
  // **Or a binding of this very link**: fresh, it needs no Announce heard since (an Announce is anonymous, its id new
  // at every start, so a restarted peer is heard under an id nobody can name until its binding arrives).
  const bool has_announced = is_signing_key_pinned && m_announceBindings.hasStamps( user.privateUuid() )
                             && ( bound_now || m_heardInBroadcast.contains( user.id() ) );
  const bool is_profile_current = has_announced && m_announceBindings.profileVersion( user.privateUuid() ) == user.profile().lastModified();
  // The extended fields have a version of their own: a peer that never
  // counted us as its Contact never sent them, and stays asked once per
  // connect -- as every peer is until its Announce has been heard.
  const bool are_details_current = has_announced && m_announceBindings.profileVersion( user.privateUuid() ) == user.profile().detailsLastModified();
  const bool is_avatar_current = has_announced && m_announceBindings.avatarVersion( user.privateUuid() ) == user.avatar().lastModified();

  // Ask this peer for its own identity essentials (displayName/color only
  // -- see UserIdentityPayload's own class comment for why these travel
  // separately from the extended UserProfile fields/avatar now), declaring
  // what we currently believe its lastModified() is (null/never-received
  // for a peer we just met -- see UserIdentityRequestPayload's own class
  // comment for why that alone is enough to make the peer send it
  // unconditionally, no separate flag needed). A peer whose changed E2E key
  // still waits for the user is asked the same way, so the change is
  // reported again (User::isE2eKeyChangePending()).
  if( is_profile_current && !user.isE2eKeyChangePending() )
    m_networkStats.noteConnectRequestSkipped();
  else
  {
    postIdentityRequest( user );
    m_profileAskedAtConnect.insert( user.id() );
  }

  // Extended profile fields + avatar: deliberately NOT a call to
  // requestUserProfileDetails() itself, which has its own different,
  // tested "immediate emit, no queuing if not currently online" shape
  // for its on-demand (console/UI) call sites -- this is the
  // connect-time path, so it belongs on the same tick-drained outbox
  // as every other announcement here, exactly like UserIdentityRequest
  // above. Never a privacy regression: canShareProfileWith() still
  // gates the *answer* on the peer's own side
  // (onUserProfileRequestReceived()/onUserAvatarRequestReceived())
  // regardless of who asked or when -- this only restores
  // automatically asking the question a peer who was offline during a
  // proactive push (Core::broadcastToOnlinePeers()) would otherwise
  // never get an answer to until some future on-demand UI action that
  // does not exist yet.
  if( are_details_current )
    m_networkStats.noteConnectRequestSkipped();
  else
  {
    postProfileRequest( user );
    m_profileAskedAtConnect.insert( user.id() );
  }

  if( is_avatar_current )
    m_networkStats.noteConnectRequestSkipped();
  else
  {
    postAvatarRequest( user );
    m_avatarAskedAtConnect.insert( user.id() );
  }

  // A binding that came first (a peer held for its judgment sends it early)
  // noted what these requests just asked: never asked twice.
  dropAnnouncedChangesAskedAtConnect( user.id() );
}

void Core::postProfileRequest( const User& user )
{
  // The extended fields' own version, never lastModified(): UserIdentity
  // moves that one for anyone.
  const UserProfileRequestPayload profile_request( user.profile().detailsLastModified() );
  post( user.id(), Message( Message::Type::UserProfileRequest, profile_request.toByteArray() ), SmartOutbox::Kind::Backlog );
}

void Core::postAvatarRequest( const User& user )
{
  const UserAvatarRequestPayload avatar_request( user.avatar().lastModified() );
  post( user.id(), Message( Message::Type::UserAvatarRequest, avatar_request.toByteArray() ), SmartOutbox::Kind::Backlog );
}

void Core::onPeerLinkUp( VNumber user_id, const PeerLink& link )
{
  restartStallAsksOf( user_id ); // a new link is a new chance for a download whose asks were spent
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  const quint64 previous_primary = m_peerLinks.primaryLinkId( user_id );
  const QList<PeerLink> links_before = m_peerLinks.links( user_id );
  // The dispute is decided here, against the pin as it is now, whatever
  // it was when judgeProvenKey() ran: the pin may have moved in between.
  PeerLink recorded = link;
  const User linked_user = m_userManager.findUser( user_id );
  const QByteArray& pinned_key = linked_user.e2ePublicKey();
  recorded.isDisputed = link.provesOtherKeyThan( pinned_key );
  m_peerLinks.addLink( user_id, recorded, preferIPv6() );
  m_pendingSight.noteLinkUp( SightPeer{ user_id, linkKeyOf( linked_user, link ) } );
  forgetRedialJudgedAfresh( linked_user, linkKeyOf( linked_user, link ) ); // its declaration may have come before its link was announced
  syncLeaseLinks( user_id );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  notePlaceOfFirstKeyToConfirm( user_id, link );
#endif
  updateNotRespondingState( user_id ); // a new link answers: a peer silent on its old one is silent no longer
  if( m_peerLinks.primaryLinkId( user_id ) != previous_primary && m_peerLinks.links( user_id ).size() > 1 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "primary link to user id" << user_id << "is now" << link.linkId
                       << "over" << qPrintable( PeerLink::className( link.linkClass ) ) << qPrintable( link.interfaceName );

  // A peer's first link is recorded and gossiped by onPeerConnected(), which follows.
  if( m_networkReachableUsers.contains( user_id ) )
    updateAnnouncedNetworkAddress( user_id );

  if( m_isPowerSaving )
    closeStandbyBluetoothLinks( user_id );

  // Over Bluetooth our LAN endpoints, to a peer the link proves; a network
  // link instead may be what an endpoint it sent found.
  if( link.isBluetooth() )
  {
    sendLanEndpointsIfDue( user_id );
    if( !recorded.isDisputed )
      noteMetOverBluetooth( linked_user );
  }
  else if( m_lanFromBluetooth.noteLinked( user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "a network link to user id" << user_id << "came up after a dial of a LAN endpoint it sent over Bluetooth";
    emit lanFromBluetoothReported( user_id, link.remoteAddress, LanFromBluetoothOutcome::Linked );
  }

  // **A key new beside another's link on this transport**: its manager
  // reports the peer connected once, at the first link, whatever key that
  // one proved. What a first link starts is started here for this key.
  const SightPeer peer{ user_id, linkKeyOf( linked_user, link ) };
  const bool joins_transport = std::ranges::any_of( links_before, [ &link ]( const PeerLink& other ) { return other.isBluetooth() == link.isBluetooth(); } );
  const bool key_had_link = std::ranges::any_of( links_before, [ & ]( const PeerLink& other ) { return linkKeyOf( linked_user, other ) == peer.key; } );
  if( !joins_transport || key_had_link )
    return;
  if( m_pendingSight.contains( peer ) )
  {
    if( link.isBluetooth() )
      m_pendingSight.noteBluetoothArrival( peer );
    else
    {
      PendingSightTable::NetworkArrival arrival;
      arrival.address = link.remoteAddress;
      m_pendingSight.noteNetworkArrival( peer, arrival );
    }
    awaitSight( peer );
  }
  else if( isLinkedPeer( user_id ) )
  {
    sendSightDeclaration( peer );
    if( peer.key == pinned_key )
      greetBesideAnotherKey( user_id );
  }
}

void Core::onManualDialGaveUp( const NetworkAddress& network_address )
{
  qCWarning( lcCore ) << qPrintable( objectName() ) << "the dial asked for to" << qPrintable( network_address.toString() )
                       << "kept failing and is no longer retried on its own";
  emit manualDialGaveUp( network_address );
}

void Core::onHostNotFound( const QString& host_name, DialReason reason )
{
  m_lookedUpHosts.insert( host_name.toLower(), QHostAddress() );
  emit addedAddressesChanged();
  if( reason != DialReason::Manual )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "found no address for" << qPrintable( host_name ) << "-- reason" << dialReasonName( reason ) << "; nothing dialed";
    return;
  }

  qCWarning( lcCore ) << qPrintable( objectName() ) << "found no address for" << qPrintable( host_name ) << ", asked for by hand";
  emit hostNotFound( host_name );
}

void Core::onHostLookedUp( const QString& host_name, const NetworkAddress& network_address, DialReason reason )
{
  m_lookedUpHosts.insert( host_name.toLower(), network_address.hostAddress() );
  emit addedAddressesChanged();
  if( reason == DialReason::Manual )
    emit manualHostLookedUp( host_name, network_address );
}

void Core::onPeerLinkDown( VNumber user_id, quint64 link_id )
{
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  const quint64 previous_primary = m_peerLinks.primaryLinkId( user_id );
  const QList<PeerLink> links_before = m_peerLinks.links( user_id );
  const auto gone_link = std::ranges::find( links_before, link_id, &PeerLink::linkId );
  const bool was_contested = isIdentityContested( user_id );
  const bool was_proven = isIdentityProven( user_id );
  m_peerLinks.removeLink( user_id, link_id, preferIPv6() );
  syncLeaseLinks( user_id );

  // What a Bluetooth link carried of the LAN goes with the last one.
  m_lanEndpointsSentOnLink.remove( link_id );
  const QList<PeerLink> links_after = m_peerLinks.links( user_id );
  if( std::ranges::none_of( links_after, []( const PeerLink& link ) { return link.isBluetooth(); } ) && m_peerLanEndpoints.remove( user_id ) )
    m_lanFromBluetooth.forgetPeer( user_id );

  // Its key's last network link, gone while that key was out of our sight: kept to be dialed when our circles bring it in.
  const User gone_user = m_userManager.findUser( user_id );
  if( gone_link != links_before.end() && !gone_link->isBluetooth()
      && std::ranges::none_of( links_after, [ & ]( const PeerLink& link ) { return !link.isBluetooth() && linkKeyOf( gone_user, link ) == linkKeyOf( gone_user, *gone_link ); } ) )
    rememberOutOfSight( user_id, *gone_link );

  // The last link proving the pin is gone and a disputed one stays: it was
  // judged while that link lived (SmartIdentityJudge's "a live link proves
  // the pin" row), a fact no longer true. Judged again, as if it had just
  // connected -- a reinstall whose old link lingered until the dead
  // timeout is then accepted (or waits) like any other.
  if( was_proven && !isIdentityProven( user_id ) )
  {
    const QList<PeerLink> remaining = m_peerLinks.links( user_id );
    const quint64 primary_link_id = m_peerLinks.primaryLinkId( user_id );
    const auto disputed = std::ranges::find_if( remaining, [ primary_link_id ]( const PeerLink& link ) { return link.isDisputed && link.linkId == primary_link_id; } );
    if( disputed != remaining.end() )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "the last link to user id" << user_id << "proving its pinned key went away -- judging the key of link" << disputed->linkId << "again";
      judgeProvenKey( user_id, disputed->staticKey, disputed->isBluetooth() );
    }
  }

  // The disputed link that kept this user's own announcements from being
  // applied (isIdentityContested()) is gone and the proven one remains:
  // what the real peer sent meanwhile was ignored, so it is asked again, its preferences too.
  if( was_contested && gone_link != links_before.end() && gone_link->isDisputed && !isIdentityContested( user_id ) && isIdentityProven( user_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the disputed link" << link_id << "to user id" << user_id << "went away -- asking its proven peer for its identity and preferences again";
    postIdentityRequests( m_userManager.findUser( user_id ) );
    offerPreferences( user_id ); // its answer brings what it changed meanwhile
  }

  // A link that is gone can no longer be the one keeping this peer
  // silent, nor the one keeping it excused: dropping the id and asking
  // again is the whole of it. Both directions matter -- the peer stops
  // being reported when its only silent link is retired, and starts
  // being reported when the link that was still answering is.
  // The flag goes with the link; what is left is to ask again whether
  // the *user* still counts as not responding.
  if( !m_peerLinks.hasLinks( user_id ) )
    return; // the peer's last link: onPeerDisconnected() follows, and handleTransportDown() forgets the rest
  if( gone_link != links_before.end() )
    forgetKeyOfGoneLink( user_id, *gone_link );
  if( !isLinkedPeer( user_id ) )
    return; // what is left is held or refused: nothing of it is reached

  // Only while the peer still has a link, and therefore still has a
  // state worth reporting: a peer whose last link has just gone is not
  // "responding again", it is leaving, and userDisconnected says that.
  // Both directions matter here -- it stops being reported when its
  // only silent link is retired, and starts being reported when the
  // link that was still answering is.
  updateNotRespondingState( user_id );

  if( link_id == previous_primary )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "primary link" << link_id << "to user id" << user_id << "went away; now" << m_peerLinks.primaryLinkId( user_id );

  failOverToRemainingLinks( user_id, link_id );
  updateAnnouncedNetworkAddress( user_id );
}

void Core::failOverToRemainingLinks( VNumber user_id, quint64 lost_link_id )
{
  const int retried_chat_messages = scheduleChatMessageRetriesAtNextTick( user_id );
  const int rerequested_transfers = rerequestActiveReceiveTransfersFrom( user_id );
  resendFinalFileChunkAcksTo( user_id );
  if( !m_pendingReadCursorChecks.contains( user_id ) )
    m_pendingReadCursorChecks.append( user_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "link" << lost_link_id << "to user id" << user_id << "went away with others left -- retrying"
                     << retried_chat_messages << "unacknowledged chat message(s), re-requesting" << rerequested_transfers << "file transfer(s), asking for"
                     << "the final acks of completed downloads, rechecking read cursors";
}

void Core::setPowerSaveProbe( PowerSaveProbeInterface* probe ) noexcept
{
  mp_powerSaveProbe = probe;
}

bool Core::isPowerSaving() const noexcept
{
  return m_isPowerSaving;
}

void Core::checkPowerSaving()
{
  const bool is_power_saving = mp_powerSaveProbe && mp_powerSaveProbe->isPowerSaving();
  if( is_power_saving == m_isPowerSaving )
    return;

  m_isPowerSaving = is_power_saving;
  qCDebug( lcCore ) << qPrintable( objectName() ) << ( is_power_saving ? "the device is saving power -- closing standby Bluetooth links" : "the device stopped saving power" );
  if( is_power_saving )
  {
    const QList<VNumber> user_ids = m_peerLinks.userIds();
    for( VNumber user_id : user_ids )
      closeStandbyBluetoothLinks( user_id );
  }
  emit powerSavingChanged( is_power_saving );
}

void Core::closeStandbyBluetoothLinks( VNumber user_id )
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( std::ranges::none_of( links, []( const PeerLink& link ) { return !link.isBluetooth(); } ) )
    return; // Bluetooth is all this peer has: nothing to stand by for

  for( const PeerLink& link : links )
  {
    if( !link.isBluetooth() )
      continue;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "closing standby Bluetooth link" << link.linkId << "to user id" << user_id << "to save power";
    emit closeBluetoothLinkRequested( user_id, link.linkId );
  }
}

void Core::updateAnnouncedNetworkAddress( VNumber user_id )
{
  // The primary link's address, unless it is loopback -- that one only means
  // something on this machine, and other peers would dial themselves --
  // Bluetooth, which has no address to dial, or IPv6 link-local. A link of
  // the preferred family first, the primary before any other.
  const bool prefer_ipv6 = preferIPv6();
  const auto announceable = []( const PeerLink& link ) { return link.linkClass != PeerLink::Class::Loopback && !link.isBluetooth() && isShareableAddress( link.remoteAddress ); };
  const auto announceable_preferred = [ &announceable, prefer_ipv6 ]( const PeerLink& link ) { return announceable( link ) && !link.isOfOtherFamily( prefer_ipv6 ); };
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const quint64 primary_link_id = m_peerLinks.primaryLinkId( user_id );
  const auto primary = std::ranges::find( links, primary_link_id, &PeerLink::linkId );
  auto announced = primary != links.end() && announceable_preferred( *primary ) ? primary : std::ranges::find_if( links, announceable_preferred );
  if( announced == links.end() )
    announced = primary != links.end() && announceable( *primary ) ? primary : std::ranges::find_if( links, announceable );
  if( announced == links.end() )
    return;

  User user = m_userManager.findUser( user_id );
  const NetworkAddress& current = user.networkAddress();
  if( !user.isValid() || ( current.hostPort() == announced->remoteAddress.hostPort()
                           && current.hostAddress().isEqual( announced->remoteAddress.hostAddress(), QHostAddress::TolerantConversion ) ) )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "now announced at" << qPrintable( announced->remoteAddress.toString() )
                     << "over its link" << announced->linkId;
  user.setNetworkAddress( announced->remoteAddress );
  m_userManager.setUser( user );
  gossipUpdatedPeerToOthers( user_id );
}

void Core::onPeerLinkRttMeasured( VNumber user_id, quint64 link_id, int rtt_msecs )
{
  m_peerLinks.recordRttSample( user_id, link_id, rtt_msecs );
}

bool Core::isUserNotResponding( VNumber user_id ) const noexcept
{
  return m_notRespondingUsers.contains( user_id );
}

void Core::onPeerLinkNotResponding( VNumber user_id, quint64 link_id )
{
  // **The table owns which links answer**: it is the class that elects
  // the primary, and all three of its elections have to honour the
  // fact. Keeping it here instead made the move a one-shot that the RTT
  // challenge undid a few ticks later.
  if( m_peerLinks.setLinkAnswering( user_id, link_id, false, preferIPv6() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "link" << m_peerLinks.primaryLinkId( user_id )
                       << "is now primary for user id" << user_id << "-- the previous one stopped answering";
    updateAnnouncedNetworkAddress( user_id );
  }

  updateNotRespondingState( user_id );
}

void Core::onPeerLinkRespondingAgain( VNumber user_id, quint64 link_id )
{
  // A link coming back does not take the primary from one that has been
  // carrying messages perfectly well: that is the RTT election's
  // business, so nothing is announced here.
  ( void )m_peerLinks.setLinkAnswering( user_id, link_id, true, preferIPv6() );
  updateNotRespondingState( user_id );
}

void Core::onLocalConnectionProblemsChanged( const QString& interface_name, bool has_problems )
{
  const bool changed = has_problems ? !m_connectionProblemInterfaces.contains( interface_name ) : m_connectionProblemInterfaces.contains( interface_name );
  if( !changed )
    return;

  if( has_problems )
    m_connectionProblemInterfaces.insert( interface_name );
  else
    m_connectionProblemInterfaces.remove( interface_name );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "connection problems on" << qPrintable( interface_name ) << ( has_problems ? "started" : "are over" );
  emit connectionProblemsChanged( interface_name, has_problems );
}

void Core::onPeerSuspected( VNumber user_id )
{
  // Every link, not one: a peer with another link that answers is not
  // suspected by anybody (updateNotRespondingState()'s own rule).
  if( !m_notRespondingUsers.contains( user_id ) )
    return;
  const User suspect = m_userManager.findUser( user_id );
  if( !suspect.isValid() )
    return;

  // "A message that expects an answer was written to X in that group":
  // a copy still Sent -- dispatched, unacknowledged -- over a direct link
  // (no relay hop recorded for it). One entry per group.
  QList<SmartPeerCheck::GroupFacts> groups;
  QSet<VNumber> seen_groups;
  for( auto it = m_pendingDeliveryAcks.cbegin(); it != m_pendingDeliveryAcks.cend(); ++it )
  {
    const ChatMessage& chat_message = it.value();
    const VNumber chat_id = chat_message.groupId();
    if( seen_groups.contains( chat_id ) || chat_message.recipientState( user_id ) != ChatMessage::ReceiptState::Sent
        || m_pendingDeliveryAckRelayHops.value( it.key() ).contains( user_id ) )
      continue;

    // The room is public, its hint is not: only about a Contact, only to
    // Contacts (isDefaultChatHintMember()).
    const bool is_default_chat = chat_id == ID_DEFAULT_CHAT;
    if( is_default_chat && !isDefaultChatHintMember( user_id ) )
      continue;

    QUuid group_uuid;
    VNumberSet members;
    if( !resolveChatParticipants( chat_id, &group_uuid, &members ) || group_uuid.isNull() )
      continue; // a private chat has no other member to tell
    seen_groups.insert( chat_id );

    SmartPeerCheck::GroupFacts group;
    group.groupId = chat_id;
    group.groupUuid = group_uuid;
    for( VNumber member_id : members )
    {
      if( member_id != user_id && !m_notRespondingUsers.contains( member_id ) && isNativeDirectPeer( member_id )
          && ( !is_default_chat || isDefaultChatHintMember( member_id ) ) )
        group.reachableMembers.append( member_id );
    }
    groups.append( group );
  }

  const QList<SmartPeerCheck::Target> targets = m_peerCheck.suspected( user_id, groups );
  if( targets.isEmpty() )
    return;

  // **Deliberately not through SmartOutbox** (SmartPeerCheck's comment):
  // on the link now or never, and bounded by hintMaxRecipients per episode.
  QHash<VNumber, int> recipients_by_group;
  for( const SmartPeerCheck::Target& target : targets )
  {
    if( isReachedOnlyThroughAnotherKey( target.recipientId ) )
      continue; // whom we suspect is nothing for a link proving another key
    const Message hint( Message::Type::PeerCheck, PeerCheckProtocol::pack( suspect.privateUuid(), target.groupUuid ) );
    emit sendMessageRequested( target.recipientId, hint, m_peerLinks.primaryLinkId( target.recipientId ), std::nullopt );
    ++recipients_by_group[ target.groupId ];
  }
  m_networkStats.notePeerChecksSent( static_cast<int>( targets.size() ) );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "asked" << targets.size() << "member(s) to check user id" << user_id;
  for( auto it = recipients_by_group.cbegin(); it != recipients_by_group.cend(); ++it )
    emit peerCheckSent( user_id, it.key(), it.value() );
}

bool Core::sendPeerCheck( VNumber recipient_id, VNumber suspect_id, const QUuid& group_uuid )
{
  const User suspect = m_userManager.findUser( suspect_id );
  if( !suspect.isValid() || !isNativeDirectPeer( recipient_id ) || isReachedOnlyThroughAnotherKey( recipient_id ) )
    return false;
  emit sendMessageRequested( recipient_id, Message( Message::Type::PeerCheck, PeerCheckProtocol::pack( suspect.privateUuid(), group_uuid ) ),
                             m_peerLinks.primaryLinkId( recipient_id ), std::nullopt );
  m_networkStats.notePeerChecksSent( 1 );
  return true;
}

void Core::onPeerCheckReceived( VNumber sender_user_id, const Message& message )
{
  m_networkStats.notePeerCheckReceived();

  QUuid suspect_uuid;
  QUuid group_uuid;
  SmartPeerCheck::RequestFacts facts;
  facts.isDecodable = PeerCheckProtocol::unpack( message.data(), suspect_uuid, group_uuid );

  // Never minted from a hint: a uuid we never met is nobody to probe.
  const User suspect = facts.isDecodable ? m_userManager.findUserByUuid( suspect_uuid ) : User();
  const VNumber suspect_id = suspect.isValid() ? suspect.id() : ID_INVALID;
  facts.isKnownPeer = suspect_id != ID_INVALID && suspect_id != ID_LOCAL_USER && suspect_id != sender_user_id;

  const Group group = facts.isDecodable ? m_groupManager.findGroupByUuid( group_uuid ) : Group();
  if( facts.isKnownPeer && group.isValid() )
  {
    // "A member as we know it" is the set the send side hints: for the
    // room of whoever is online now, its members that count as a Contact
    // right now (isDefaultChatHintMember()) -- never a stranger merely
    // online on the same Wi-Fi.
    const bool is_default_chat = group.id() == ID_DEFAULT_CHAT;
    const bool is_custom = group.groupType() == Group::CustomGroup;
    const auto is_member = [ this, &group, is_default_chat ]( VNumber user_id )
    {
      return is_default_chat ? isDefaultChatHintMember( user_id ) : group.hasUser( user_id );
    };
    const bool we_are_member = is_default_chat ? m_userManager.localUser().preferences().participatesInDefaultChat() : group.hasUser( ID_LOCAL_USER );
    facts.isMember = ( is_default_chat || is_custom ) && we_are_member && is_member( sender_user_id ) && is_member( suspect_id );
  }
  facts.isDirect = facts.isKnownPeer && isNativeDirectPeer( suspect_id );
  facts.isAlreadyKnown = facts.isKnownPeer && m_notRespondingUsers.contains( suspect_id );

  const SmartPeerCheck::Decision decision = m_peerCheck.onRequest( sender_user_id, suspect_id, facts );
  const VNumber group_id = group.isValid() ? group.id() : ID_INVALID;
  if( !decision.isScheduled )
  {
    m_networkStats.notePeerCheckIgnored( decision.reason );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a hint from user id" << sender_user_id << "about user id" << suspect_id
                       << "--" << qPrintable( PeerCheckProtocol::ignoreReasonName( decision.reason ) );
    emit peerCheckReceived( sender_user_id, suspect_id, group_id, false, PeerCheckProtocol::ignoreReasonName( decision.reason ) );
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "asks us to check user id" << suspect_id << "-- in" << decision.dueInMsecs << "ms";
  emit peerCheckReceived( sender_user_id, suspect_id, group_id, true, QString() );
  armPeerCheckTimer();
}

void Core::onPeerCheckTimer()
{
  // The facts at the moment it acts: still Online over a native link,
  // still not known to be silent. The network thread re-reads its own.
  for( VNumber suspect_id : m_peerCheck.takeDue() )
  {
    if( m_notRespondingUsers.contains( suspect_id ) )
      m_networkStats.notePeerCheckIgnored( PeerCheckProtocol::IgnoreReason::AlreadyKnown );
    else if( !isNativeDirectPeer( suspect_id ) )
      m_networkStats.notePeerCheckIgnored( PeerCheckProtocol::IgnoreReason::NotDirect );
    else
      emit peerCheckRequested( suspect_id );
  }
  armPeerCheckTimer();
}

void Core::armPeerCheckTimer()
{
  const qint64 due_in_msecs = m_peerCheck.msecsUntilNextDue();
  if( due_in_msecs < 0 )
  {
    m_peerCheckTimer.stop();
    return;
  }
  m_peerCheckTimer.start( static_cast<int>( std::min<qint64>( due_in_msecs, std::numeric_limits<int>::max() ) ) );
}

bool Core::isNativeDirectPeer( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user_id ) )
    return false; // the bridge speaks no PeerCheck, and no native link of ours reaches it
#endif
  return m_userManager.findUser( user_id ).status() == User::Online && m_networkReachableUsers.contains( user_id ) && !primaryLinkIsBluetooth( user_id );
}

void Core::redialSilentPeer( VNumber user_id )
{
  // **A new link now, not the old one's close**: a link gone silent with no
  // link-down (a Wi-Fi gone quiet, a NAT that forgot it) is closed only by
  // its dead timeout, tens of seconds on; a link dialed now takes the primary
  // the moment it is up (a new link on the primary's path), and the silent
  // one is retired after it. Over the LAN only: Bluetooth and the relay have
  // their own ways back.
  if( !m_networkReachableUsers.contains( user_id ) || primaryLinkIsBluetooth( user_id ) )
    return;
  const User user = m_userManager.findUser( user_id );
  const NetworkAddress announced = user.networkAddress();
  QList<NetworkAddress> candidates{ announced };
  const QList<LeaseClaim> claims = m_leases.claims( user.privateUuid() );
  if( const std::optional<LeaseClaim> latest = m_leases.latestBroadcastClaim( user.privateUuid() ); latest.has_value() )
    candidates.append( latest->address );
  for( const LeaseClaim& claim : claims )
  {
    // A link's remote end may be a port it dialed from: its host, at the port it listens on.
    if( claim.source == LeaseClaim::Source::Connection && announced.hostPort() != 0 )
      candidates.append( NetworkAddress( claim.address.hostAddress(), announced.hostPort() ) );
    else
      candidates.append( claim.address );
  }
  for( const NetworkAddress& address : std::as_const( candidates ) )
  {
    if( !address.isHostAddressValid() || !isOnJoinedNetwork( address.hostAddress() ) )
      continue;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dialing user id" << user_id << "again at" << qPrintable( address.toString() ) << "-- every link of it is silent";
    emit directConnectRequested( address, DialReason::Redial );
    return;
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is silent on every link and has no address on a network still joined -- not dialed again";
}

bool Core::isOnJoinedNetwork( const QHostAddress& host ) const
{
  const QList<JoinedNetwork>& joined = m_localNetworks.joinedNetworks();
  if( joined.isEmpty() || host.isLoopback() )
    return true;
  for( const JoinedNetwork& network : joined )
  {
    for( const QNetworkAddressEntry& entry : network.addressEntries )
    {
      if( host.isInSubnet( entry.ip(), entry.prefixLength() ) )
        return true;
    }
  }
  return false;
}

void Core::updateNotRespondingState( VNumber user_id )
{
  // **Every link, not any link**: a node may hold more than one link to
  // the same user, and the probe fails on the link a message went out
  // over while another one is reading fine. A single failing link is
  // taken out of the send path by PeerLinkTable itself and dies on its
  // own at the dead timeout; the user's own state must not move for it.
  //
  // **A peer with no links at all is not "every link silent"**: there
  // is nothing there to be silent, and a peer nobody is connected to is
  // Offline, which userDisconnected has already said.
  const bool every_link_is_silent = m_peerLinks.hasLinks( user_id ) && !m_peerLinks.hasAnsweringLink( user_id );

  if( every_link_is_silent == m_notRespondingUsers.contains( user_id ) )
    return; // nothing the outside world can see has changed

  if( every_link_is_silent )
  {
    m_notRespondingUsers.insert( user_id );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is not responding on any of its" << m_peerLinks.links( user_id ).size() << "link(s)";
    redialSilentPeer( user_id );
  }
  else
  {
    m_notRespondingUsers.remove( user_id );
    m_peerCheck.peerRecovered( user_id ); // its episode is over: a new silence may be told about again
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << user_id << "is responding again";
  }

  emit userNotRespondingChanged( user_id, every_link_is_silent );
}

QList<PeerLink> Core::peerLinks( VNumber user_id ) const
{
  return m_peerLinks.links( user_id );
}

quint64 Core::primaryLinkId( VNumber user_id ) const
{
  return m_peerLinks.primaryLinkId( user_id );
}

void Core::closePeerLink( VNumber user_id, quint64 link_id )
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const auto link = std::ranges::find( links, link_id, &PeerLink::linkId );
  if( link != links.end() && link->isBluetooth() )
    emit closeBluetoothLinkRequested( user_id, link_id );
  else
    emit closeNetworkLinkRequested( user_id, link_id );
}

void Core::onPeerDisconnected( VNumber user_id )
{
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  // NetworkManager reports every linkDown() first; this only guards against a
  // missed one -- a losing duplicate of two links dialed at once may be.
  // **A link missed is gone all the same**: its peer's word is remembered as
  // onPeerLinkDown() would, before an unjudged row is forgotten below.
  const QList<PeerLink> links_missed = m_peerLinks.links( user_id );
  m_peerLinks.removeLinks( user_id, false );
  syncLeaseLinks( user_id );
  QSet<QByteArray> keys_remembered; // one entry a key, its latest link's
  for( qsizetype i = links_missed.size() - 1; i >= 0; --i )
  {
    const PeerLink& missed = links_missed.at( i );
    const QByteArray key = linkKeyOf( m_userManager.findUser( user_id ), missed );
    if( missed.isBluetooth() || keys_remembered.contains( key ) )
      continue;
    keys_remembered.insert( key );
    rememberOutOfSight( user_id, missed );
  }
  forgetRelayDropsOf( user_id );
  const QList<QByteArray> held_keys = m_pendingSight.keysOf( user_id );
  const bool was_reachable = m_networkReachableUsers.contains( user_id );
  for( const QByteArray& key : held_keys )
  {
    const SightPeer peer{ user_id, key };
    if( const std::optional<PendingSightTable::Entry> gone = m_pendingSight.noteTransportGone( peer, false ); gone.has_value() )
      endHeldPeer( peer, *gone );
  }
  if( hasLegacyLink( user_id ) )
    return; // a native link under a 5.x contact's uuid ended: theirs is up
  if( !held_keys.isEmpty() && !was_reachable )
  {
    dropNetworkAsksOf( user_id );
    return; // never reachable: nothing to take offline
  }
  endNetworkReach( user_id );
}

bool Core::hasLegacyLink( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_legacyLinkHosts.contains( user_id );
#else
  Q_UNUSED( user_id )
  return false;
#endif
}

void Core::dropNetworkAsksOf( VNumber user_id )
{
  // Network-only, and deliberately ahead of handleTransportDown() -- see
  // pauseFileTransfersForDisconnectedPeer()'s own doc comment on why this can't
  // just live inside that shared helper.
  pauseFileTransfersForDisconnectedPeer( user_id );
  m_requestsHeldForKeyChange.remove( user_id ); // its reconnect asks again by itself
  m_profileAskedAtConnect.remove( user_id );
  m_avatarAskedAtConnect.remove( user_id );
  m_identityRequestsAwaitingBinding.remove( user_id ); // its link closed before its binding: nothing posted
  m_directPeerHostAddresses.remove( user_id );
}

void Core::endNetworkReach( VNumber user_id )
{
  dropNetworkAsksOf( user_id );
  handleTransportDown( user_id, m_networkReachableUsers );
  releaseAnnounceBinding( user_id );
}

void Core::forgetKeyOfGoneLink( VNumber user_id, const PeerLink& gone_link )
{
  const User user = m_userManager.findUser( user_id );
  const SightPeer peer{ user_id, linkKeyOf( user, gone_link ) };
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const bool key_on_transport = std::ranges::any_of( links, [ & ]( const PeerLink& link ) { return link.isBluetooth() == gone_link.isBluetooth() && linkKeyOf( user, link ) == peer.key; } );
  if( !key_on_transport && m_pendingSight.contains( peer ) )
  {
    if( const std::optional<PendingSightTable::Entry> gone = m_pendingSight.noteTransportGone( peer, gone_link.isBluetooth() ); gone.has_value() )
      endHeldPeer( peer, *gone );
  }
  else if( std::ranges::none_of( links, [ & ]( const PeerLink& link ) { return linkKeyOf( user, link ) == peer.key; } ) )
  {
    // The key's last link: its word goes with it, and the person's is kept as at their last link.
    if( peer.key == personKeyOf( user ) )
      keepLinkWord( user_id );
    forgetWordsOf( peer );
    m_linksClosingForSight.remove( peer );
  }

  // **A link held or refused reaches nobody**: with no judged one left on a
  // transport, the peer is gone from it, though its manager still counts it there.
  const auto only_held_on = [ & ]( bool bluetooth )
  {
    const auto on_transport = [ bluetooth ]( const PeerLink& link ) { return link.isBluetooth() == bluetooth; };
    return std::ranges::any_of( links, on_transport )
           && std::ranges::all_of( links, [ & ]( const PeerLink& link ) { return !on_transport( link ) || m_pendingSight.contains( SightPeer{ user_id, linkKeyOf( user, link ) } ); } );
  };
  if( m_networkReachableUsers.contains( user_id ) && !hasLegacyLink( user_id ) && only_held_on( false ) )
    endNetworkReach( user_id );
  if( m_bluetoothReachableUsers.contains( user_id ) && only_held_on( true ) )
  {
    handleTransportDown( user_id, m_bluetoothReachableUsers );
    releaseAnnounceBinding( user_id );
  }
}

void Core::onBluetoothPeerDisconnected( VNumber user_id )
{
  const auto transport_noted = qScopeGuard( [ this, user_id ]() { noteTransportOf( user_id ); } ); // after every early return too
  m_peerLinks.removeLinks( user_id, true, preferIPv6() ); // BluetoothManager reports linkDown() first; this only guards against a missed one
  syncLeaseLinks( user_id );
  forgetRelayDropsOf( user_id );
  const QList<QByteArray> held_keys = m_pendingSight.keysOf( user_id );
  const bool was_reachable = m_bluetoothReachableUsers.contains( user_id );
  for( const QByteArray& key : held_keys )
  {
    const SightPeer peer{ user_id, key };
    if( const std::optional<PendingSightTable::Entry> gone = m_pendingSight.noteTransportGone( peer, true ); gone.has_value() )
      endHeldPeer( peer, *gone );
  }
  if( !held_keys.isEmpty() && !was_reachable )
    return;
  handleTransportDown( user_id, m_bluetoothReachableUsers );
  // After it, when Bluetooth no longer counts: with no network link either, a file or a voice message on its way
  // waits for the next link, as when the network goes, instead of reading on for a link that is not there.
  if( !m_networkReachableUsers.contains( user_id ) )
    pauseFileTransfersForDisconnectedPeer( user_id );
  releaseAnnounceBinding( user_id );
}

void Core::handleTransportDown( VNumber user_id, QSet<VNumber>& reachable_users )
{
  const qsizetype network_reachable_before = m_networkReachableUsers.size();
  reachable_users.remove( user_id );

  // Before the early return below, and keyed off the network set really
  // having shrunk rather than off which set was passed in: gossip only
  // travels over the network transport -- see forgetPeerListGossipState().
  if( m_networkReachableUsers.size() != network_reachable_before )
  {
    m_reachablePeerSetChangedAtMsecs = m_monotonicClock.elapsed();
    ++m_reachablePeerSetVersion;
    forgetPeerListGossipState( user_id );
  }

  if( m_networkReachableUsers.contains( user_id ) || m_bluetoothReachableUsers.contains( user_id ) )
    return; // still reachable over the other transport -- see onPeerDisconnected()'s own comment

  // Its circles may change while it is away: its link's word is kept as
  // its latest, until a newer one (an Announce, a far list not seen since,
  // its next link) -- never forgotten here, which would hand the verdict
  // back to the Announce that word had overruled.
  keepLinkWord( user_id );
  m_liveLinkWords.remove( user_id );
  m_bindingsOfOtherKeys.remove( user_id );
  m_refusedByPeerOutOfSight.remove( user_id );
  m_peerPreferencesOnTheirWay.remove( user_id ); // its link's exchange is over
  m_linksClosingForSight.removeIf( [ user_id ]( const SightPeer& peer ) { return peer.userId == user_id; } );

  // Unreachable now, so "it owes us an answer" has stopped being a
  // statement about anything. **Dropped silently, with no
  // userNotRespondingChanged( false )**: the peer is not responding
  // again, it is gone, and userDisconnected says exactly that. Leaving
  // it behind is what made a peer that had been frozen come back on a
  // new link still flagged, with no event able to clear it.
  m_notRespondingUsers.remove( user_id );
  m_peerCheck.peerRecovered( user_id );

  User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  // Still heard, perhaps: whether we reach it again is the redial's to
  // say first -- SmartHeardUnreached's grace starts again from here.
  m_heardUnreached.noteReachLost( user.privateUuid(), m_monotonicClock.elapsed() );

  user.setStatus( User::Offline );
  const bool presence_cleared = user.peerPresence().status != PresenceStatus::Available;
  user.setPeerPresence( PeerPresence() ); // a presence lasts no longer than the last link
  m_toldPresenceOtherwise.remove( user_id );
  m_toldDeviceName.remove( user_id );
  m_presenceWaiting.remove( user_id );
  m_presencePace.forget( user_id );
  user.setLastConnection( m_clockGuard.now() );
  user.setLastSeenActiveDay( m_activeDayCalendar.today() );
  m_lastSeenSavedAtMsecs.remove( user_id ); // written below: the next link's first message writes again
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  user.setLegacy( false ); // runtime-only: "reached through the bridge right now"
#endif
  m_userManager.setUser( user );
  emit userUpdated( user_id ); // persists the fresh lastConnection() -- see User::toJsonObject()'s own comment
  if( presence_cleared )
    emit peerPresenceStatusChanged( user_id );

  // Unconditional, regardless of the offline peer's own declared
  // preference: the Default group is meant to reflect who is currently
  // connected and willing, and an offline peer is never either.
  m_groupManager.defaultGroup().removeUser( user_id );
  refreshDefaultChatCap(); // the room's reach follows a departure at once

  // A stale "is typing" balloon otherwise lingers until the tick-based
  // expiry alone catches up -- known-offline is a stronger, immediate
  // signal than that safety net.
  clearTypingForDisconnectedUser( user_id );

  // Relay routes: this node can no longer relay through user_id, and no
  // longer offers a route to user_id itself.
  forgetRelayRoutesVia( user_id );
  gossipWithdrawnPeerToOthers( user_id );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "peer offline:" << qPrintable( LogText::quoted( user.profile().displayName() ) )
                     << "(id" << user_id << ")";
  emit userDisconnected( user_id );
}

void Core::noteHeardFrom( VNumber user_id )
{
  User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() || !user.lastConnection().isValid() )
    return;
  user.setLastConnection( m_clockGuard.now() );
  m_userManager.setUser( user );
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const auto saved = m_lastSeenSavedAtMsecs.constFind( user_id );
  if( saved != m_lastSeenSavedAtMsecs.cend() && now_msecs - *saved < m_keepaliveConfig.lastSeenSaveIntervalMsecs )
    return;
  m_lastSeenSavedAtMsecs.insert( user_id, now_msecs );
  emit userSaveRequested( user_id ); // nothing to show: "last seen" is shown only once it is offline
}

void Core::stampLastSeenAtStop()
{
  const QDateTime now = m_clockGuard.now();
  int stamped = 0;
  QList<VNumber> online_ids;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( user.status() == User::Online )
      online_ids.append( user.id() );
  }
  for( VNumber user_id : online_ids )
  {
    User user = m_userManager.findUser( user_id );
    user.setLastConnection( now );
    m_userManager.setUser( user );
    emit userSaveRequested( user.id() );
    ++stamped;
  }
  m_lastSeenSavedAtMsecs.clear();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "stops:" << stamped << "peer(s) online last seen now";
}

void Core::onMessageReceived( VNumber user_id, const Message& message, const QByteArray& link_key )
{
  // **The key of the link it came on decides its sight**, never the user's
  // alone: another key under the same uuid is judged on its own word.
  // Relayed, it came on no link of theirs: the pinned key opened it. A link
  // that proved none (a 5.x peer's) is never a key still to confirm.
  const User sender = m_userManager.findUser( user_id );
  const SightPeer peer{ user_id, !link_key.isEmpty() ? link_key : m_deliveringRelayedMessage ? sender.e2ePublicKey() : personKeyOf( sender ) };

  // Single choke point for "discard anything from a blocked peer",
  // covering every Message::Type below rather than repeating
  // isUserBlocked() per handler. Reaches relayed traffic too: a
  // Message::Type::Relay envelope addressed here is unwrapped and
  // re-enters this same switch via onRelayMessageReceived()'s own
  // onMessageReceived( origin_id, inner_message ) call, so this check
  // fires again there against the true origin -- exactly the loophole
  // that made a blocked peer's traffic still arrive via some other,
  // non-blocked relay hop. Relay itself is exempt here: user_id is only
  // that immediate forwarding hop, never the origin, and the origin isn't
  // known/blockable until the envelope is decoded. Silent, not an error
  // reply: a blocked sender must not learn anything about whether their
  // message was seen.
  if( message.type() != Message::Type::Relay && isUserBlocked( m_userManager.findUser( user_id ).privateUuid() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "silently discarding Message::Type" << static_cast<int>( message.type() )
                       << "from blocked user id" << user_id;
    return;
  }

  // Sight, beside the block: a peer held until its circles are judged
  // has what it sends kept for its admission -- its preferences alone are
  // read now, since they decide -- and a peer judged out of sight is
  // heard no more, relayed traffic included (the envelope's origin comes
  // back through here). Relay itself is exempt as above; a SightDeclaration
  // always passes, since it is what judges, and new ones may bring a peer
  // back into sight. **Its preferences and their exchange are held like the
  // rest**: answered only once we accept it, so nothing of ours but the
  // declaration goes before our verdict.
  // **Its AnnounceBinding is never held nor dropped for sight**: it is what
  // lets an Announce judge the link as its declaration would -- one heard
  // before the link, or a newer one bringing the peer back -- and it
  // carries only ids and their proofs.
  if( message.type() != Message::Type::SightDeclaration && message.type() != Message::Type::AnnounceBinding )
  {
    if( m_pendingSight.isWaiting( peer ) )
    {
      holdForSight( peer, message );
      return;
    }
    if( m_pendingSight.isRefused( peer )
        || ( message.type() != Message::Type::Relay && ( m_deliveringRelayedMessage ? isUserKnownOutOfSight( user_id ) : isLinkOutOfSight( peer ) ) )
        || ( m_deliveringRelayedMessage && !isInSightAcrossAHop( user_id ) ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding Message::Type" << static_cast<int>( message.type() )
                         << "from user id" << user_id << "-- out of sight of our circles";
      return;
    }
  }

  // **A peer list travels only over a direct link**: what it says is who
  // the sender reaches itself, which a far origin's list says nothing about
  // from here, and a request answered through a relay would hand a whole
  // list to anyone who can send an envelope.
  if( m_deliveringRelayedMessage
      && ( message.type() == Message::Type::PeerListGossip || message.type() == Message::Type::PeerListDigest || message.type() == Message::Type::PeerListRequest ) )
  {
    m_networkStats.noteRelayedPeerListMessageDropped();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a relayed peer-list message of type" << static_cast<int>( message.type() ) << "originating from user id" << user_id;
    return;
  }

  // Heard from it, whatever it says -- first-hand only: a Relay envelope speaks for its hop, never for its origin.
  if( !m_deliveringRelayedMessage )
    noteHeardFrom( user_id );

  switch( message.type() )
  {
  case Message::Type::UserPreferences:
    onUserPreferencesMessageReceived( user_id, message );
    return;
  case Message::Type::PreferencesExchange:
    onPreferencesExchangeReceived( user_id, message );
    return;
  case Message::Type::PresenceStatus:
    onPresenceStatusReceived( user_id, message );
    return;
  case Message::Type::UserIdentityRequest:
    onUserIdentityRequestReceived( user_id, message );
    return;
  case Message::Type::UserIdentity:
    m_profileAskedAtConnect.remove( user_id ); // answered: a binding after it is news again
    onUserIdentityMessageReceived( user_id, message );
    return;
  case Message::Type::UserProfileRequest:
    onUserProfileRequestReceived( user_id, message );
    return;
  case Message::Type::UserProfile:
    m_profileAskedAtConnect.remove( user_id );
    onUserProfileMessageReceived( user_id, message );
    return;
  case Message::Type::UserAvatarRequest:
    onUserAvatarRequestReceived( user_id, message );
    return;
  case Message::Type::UserAvatar:
    m_avatarAskedAtConnect.remove( user_id );
    onUserAvatarMessageReceived( user_id, message );
    return;
  case Message::Type::Group:
    onGroupMessageReceived( user_id, message );
    return;
  case Message::Type::GroupDigest:
    onGroupDigestReceived( user_id, message );
    return;
  case Message::Type::GroupRequest:
    onGroupRequestReceived( user_id, message );
    return;
  case Message::Type::GroupNotMember:
    onGroupNotMemberReceived( user_id, message );
    return;
  case Message::Type::AnnounceBinding:
    onAnnounceBindingReceived( peer, message );
    return;
  case Message::Type::SightDeclaration:
    onSightDeclarationReceived( peer, message );
    return;
  case Message::Type::ChatMessage:
    onChatMessageReceived( user_id, message );
    return;
  case Message::Type::ChatMessageReceipt:
    onChatMessageReceiptReceived( user_id, message );
    return;
  case Message::Type::ChatMessageRead:
    onChatMessageReadReceived( user_id, message );
    return;
  case Message::Type::ChatMessageReadRequest:
    onChatMessageReadRequestReceived( user_id, message );
    return;
  case Message::Type::Relay:
    onRelayMessageReceived( user_id, message );
    return;
  case Message::Type::PeerListGossip:
    onGossipMessageReceived( user_id, message );
    return;
  case Message::Type::PeerListDigest:
    onPeerListDigestReceived( user_id, message );
    return;
  case Message::Type::PeerListRequest:
    // Carries no payload at all, so there is nothing to decode and
    // nothing that can be malformed -- see Message::Type::PeerListRequest.
    onPeerListRequestReceived( user_id );
    return;
  case Message::Type::PeerCheck:
    onPeerCheckReceived( user_id, message );
    return;
  case Message::Type::LanEndpoints:
    onLanEndpointsMessageReceived( user_id, message );
    return;
  case Message::Type::RelayRefusal:
    onRelayRefusalReceived( user_id, message );
    return;
  case Message::Type::UnknownTypeNotice:
    onUnknownTypeNoticeReceived( user_id, message );
    return;
  case Message::Type::PluginData:
    onPluginDataReceived( user_id, message );
    return;
  case Message::Type::LiveChannelFrame:
    onLiveChannelFrameReceived( user_id, message );
    return;
  case Message::Type::FileTransferRequest:
    onFileTransferRequestMessageReceived( user_id, message );
    return;
  case Message::Type::FileTransferControl:
    onFileTransferControlMessageReceived( user_id, message );
    return;
  case Message::Type::FileChunk:
    onFileChunkMessageReceived( user_id, message );
    return;
  case Message::Type::FileChunkAck:
    onFileChunkAckMessageReceived( user_id, message );
    return;
  case Message::Type::TypingIndicator:
    onTypingIndicatorReceived( user_id, message );
    return;
  case Message::Type::ChatMessageReaction:
    onChatMessageReactionReceived( user_id, message );
    return;
  case Message::Type::ChatMessageEdit:
  case Message::Type::ChatMessageDelete:
  case Message::Type::ChatPollClose:
    onChatMessageChangeReceived( user_id, message );
    return;
  case Message::Type::ChatPollVote:
    onChatPollVoteReceived( user_id, message );
    return;
  case Message::Type::ChatMessageChangeAck:
    onChatMessageChangeAckReceived( user_id, message );
    return;
  case Message::Type::ConnectionTestRequest:
    onConnectionTestRequestReceived( user_id, message );
    return;
  case Message::Type::ConnectionTestReply:
    onConnectionTestReplyReceived( user_id, message );
    return;
  case Message::Type::IdentityCardRequest:
    onIdentityCardRequestReceived( user_id, message );
    return;
  case Message::Type::IdentityCards:
    onIdentityCardsReceived( user_id, message );
    return;
  case Message::Type::LinkRetire:
  case Message::Type::LinkRetireAck:
    // Transport-level, answered by NetworkManager on the link itself
    // (Connection never forwards them): reaching Core means another
    // transport or a relayed envelope carried one, never worth a reply.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a link retire message that did not come from a TCP link, from user id" << user_id;
    return;
  default:
    if( message.type() < Message::Type::FirstParsedType )
    {
      // A transport-level or reserved-for-future type reaching this switch
      // at all is already unusual (see FirstParsedType's own comment on
      // what normally intercepts these before Core ever sees them), but
      // not hostile or worth telling the peer about -- just note it
      // locally.
      if( m_malformedWarned.first( user_id, message.type() ) )
        qCWarning( lcCore ) << qPrintable( objectName() ) << "silently discarding a reserved or transport-level Message::Type"
                             << static_cast<int>( message.type() ) << "from user id" << user_id << "-- further ones of this type from it at debug level";
      else
        qCDebug( lcCore ) << qPrintable( objectName() ) << "silently discarding a reserved or transport-level Message::Type" << static_cast<int>( message.type() ) << "from user id" << user_id;
      return;
    }

    // A known type with no case above: nothing a peer of the same build
    // sends. Logged only -- no reply, since before 6.0.0 every peer speaks
    // the same protocol.
    if( m_malformedWarned.first( user_id, message.type() ) )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding Message::Type" << static_cast<int>( message.type() )
                           << "from user id" << user_id << "-- no handler for it; further ones of this type from it at debug level";
    else
      qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding Message::Type" << static_cast<int>( message.type() ) << "from user id" << user_id << "-- no handler for it";
    return;
  }
}

void Core::onPluginDataReceived( VNumber user_id, const Message& message )
{
  if( isPluginPeerRefused( user_id ) )
  {
    m_networkStats.notePluginDataDropped();
    return;
  }
  mp_pluginHost->onPluginDataReceived( user_id, message );
}

void Core::onLiveChannelFrameReceived( VNumber user_id, const Message& message )
{
  if( isPluginPeerRefused( user_id ) )
  {
    m_networkStats.notePluginDataDropped();
    return;
  }
  mp_pluginHost->onLiveChannelFrameReceived( user_id, message );
}

void Core::warnMalformed( VNumber user_id, Message::Type type )
{
  if( m_malformedWarned.first( user_id, type ) )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a malformed" << qPrintable( Message::typeName( type ) ) << "message from user id" << user_id
                         << "-- further ones of this type from it at debug level";
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding a malformed" << qPrintable( Message::typeName( type ) ) << "message from user id" << user_id;
}

void Core::onUnsupportedMessageTypeReceived( VNumber user_id, qint32 raw_type_value )
{
  m_networkStats.noteUnknownTypeReceived();

  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || isUserBlocked( user.privateUuid() ) )
    return; // a blocked sender learns nothing, this included
  if( !m_unknownTypeLedger.noteUnknownTypeReceived( user_id, raw_type_value ) )
    return; // logged and answered once per (peer, type) per run

  qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( LogText::quoted( user.profile().displayName() ) ) << "(user id" << user.id() << ")" << "sent Message::Type" << raw_type_value
                       << "that this build does not know (appVersion" << user.systemInfo().appVersion() << ") -- telling it once";
  const UnknownTypeNoticePayload notice( raw_type_value, m_userManager.localUser().systemInfo().appVersion() );
  post( user_id, Message( Message::Type::UnknownTypeNotice, notice.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onUnknownTypeNoticeReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const UnknownTypeNoticePayload notice = UnknownTypeNoticePayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  // A plaintext envelope only claims its origin: any hop on the way could
  // write it, and a notice stops a type and tells the user -- so a notice
  // that arrived in such an envelope is refused: it must come over a proven
  // path.
  if( m_deliveringPlaintextRelay )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring an UnknownTypeNotice relayed in plaintext, claimed by user id" << sender_user_id;
    return;
  }

  User user = m_userManager.findUser( sender_user_id );
  if( !user.isValid() )
    return;

  if( !notice.appVersion().isEmpty() && notice.appVersion() != user.systemInfo().appVersion() )
  {
    UserSystemInfo system_info = user.systemInfo();
    system_info.setAppVersion( notice.appVersion() );
    user.setSystemInfo( system_info );
    m_userManager.setUser( user );
  }

  // Only a type we could have sent: anything else is noise, never a reason to stop anything.
  if( !m_unknownTypeLedger.isTypeWeSend( notice.type() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring an UnknownTypeNotice from user id" << sender_user_id << "about type" << notice.type() << "-- not one we send";
    return;
  }

  if( !m_unknownTypeLedger.noteTypeRefused( sender_user_id, notice.type() ) )
    return;

  // A connection test's request: the test itself says the answerer is an
  // older BeeBEEP -- no message of the person's was lost, no chat line.
  if( notice.type() == static_cast<qint32>( Message::Type::ConnectionTestRequest ) )
  {
    m_connectionTestRunner.noteRequestRefused( sender_user_id );
    return;
  }

  // The groups' resync: no message of the person's was lost. A peer that
  // cannot read a digest gets the snapshots it stands for, as before; it
  // never sends a digest itself, so it is never sent a request.
  if( notice.type() == static_cast<qint32>( Message::Type::GroupDigest ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "cannot read a GroupDigest -- sending it the group snapshots instead";
    postGroupSnapshotsForResync( sender_user_id );
    return;
  }
  if( notice.type() == static_cast<qint32>( Message::Type::GroupRequest ) )
    return;
  // Our presence: no message of the person's was lost; the ledger already stops sending it.
  if( notice.type() == static_cast<qint32>( Message::Type::PresenceStatus ) )
    return;

  const int dropped = m_outbox.removeIf( sender_user_id, [ &notice ]( const Message& queued ) { return static_cast<qint32>( queued.type() ) == notice.type(); } );
  qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( LogText::quoted( user.profile().displayName() ) ) << "(user id" << user.id() << ")" << "cannot read Message::Type" << notice.type()
                       << "(appVersion" << notice.appVersion() << ") -- no longer sent to it this run," << dropped << "queued dropped";
  addSystemLine( sender_user_id, tr( "%1 uses an older BeeBEEP (%2): a message of a kind it cannot read was not delivered." )
                                   .arg( user.profile().displayName(), notice.appVersion().isEmpty() ? QStringLiteral( "?" ) : notice.appVersion() ) );
}

bool Core::isRefusedByPeer( VNumber user_id, const Message& message ) const
{
  if( !m_unknownTypeLedger.isTypeRefused( user_id, static_cast<qint32>( message.type() ) ) )
    return false;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "not sending Message::Type" << static_cast<int>( message.type() ) << "to user id" << user_id
                     << "-- it told us it cannot read it";
  return true;
}

bool Core::sendUnknownTypeForTest( VNumber user_id, qint32 raw_type )
{
  if( raw_type < static_cast<qint32>( Message::Type::NumMessageTypes ) || !m_userManager.findUser( user_id ).isValid() )
    return false;
  m_unknownTypeLedger.noteTypeSentForTest( raw_type );
  post( user_id, Message( static_cast<Message::Type>( raw_type ) ), SmartOutbox::Kind::Fresh );
  return true;
}

void Core::onSystemSuspending( const std::function<void()>& bye_written )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "reacting to a real OS suspend -- saying Bye and going offline until the resume";
  m_systemSuspended = true;
  emit departureRequested( bye_written );
  emit disconnectAllRequested();
  stopBluetoothSearch();
  reconsiderBluetoothAlwaysOn();
  emit bluetoothLinksCloseRequested();
}

void Core::onSystemResumed()
{
  if( std::exchange( m_systemSuspended, false ) )
  {
    emit presenceReturnRequested();
    reconsiderBluetoothAlwaysOn();
  }
  if( !m_networkMonitor.isOnline() )
    return; // no network yet; NetworkMonitor's own future transition will handle it

  qCDebug( lcCore ) << qPrintable( objectName() ) << "resumed with network already available -- announcing from the start burst";
  refreshLocalLanEndpoints();
  emit presenceRestartRequested();
}

void Core::onBroughtBackToFront()
{
  if( !m_networkMonitor.isOnline() )
    return; // no network: its return searches, onNetworkOnlineStateChanged()

  qCDebug( lcCore ) << qPrintable( objectName() ) << "back in front -- opening the listening sockets again and searching the LAN";
  emit listenersReopenRequested();
  searchUsers( SearchAskedBy::Automatic, true, false, false );
}

void Core::onNetworkOnlineStateChanged( bool is_online )
{
  if( is_online )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "network is available again -- announcing from the start burst";
    refreshLocalLanEndpoints();
    emit presenceRestartRequested();
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "network is no longer available -- going offline";
    refreshLocalLanEndpoints(); // an address of a network just left is told to nobody met over Bluetooth
    emit disconnectAllRequested();
  }
}

void Core::onBackgroundWake()
{
  m_backgroundWakeOpen = true;
  m_backgroundWakeRoundOpen = false;
  m_backgroundWakeDialsAsked = false;
  m_backgroundWakeClock.start();
  if( !m_networkStarted || !m_networkMonitor.isOnline() )
  {
    settleBackgroundWake( "no network, nothing to ask" );
    return;
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "background wake -- asking every open link, closing the ones silent after"
                    << m_wakeConfig.backgroundWakeProbeMsecs << "ms";
  emit backgroundWakeProbeRequested( m_wakeConfig.backgroundWakeProbeMsecs );
}

void Core::onBackgroundWakeProbesSettled( int asked, int closed )
{
  if( !m_networkStarted )
  {
    settleBackgroundWake( "the network stopped" );
    return;
  }

  // Whoever has no link now -- the peers the probe just closed among them,
  // their own disconnection already handled: queued from the same thread
  // before this.
  QList<KnownAddress> rows;
  QSet<QUuid> peers;
  for( const KnownAddress& row : std::as_const( m_savedKnownAddresses ) )
  {
    const User user = m_userManager.findUserByUuid( row.userUuid );
    if( !user.isValid() || isUserBlocked( row.userUuid ) || user.status() == User::Online )
      continue;
    rows.append( row );
    peers.insert( row.userUuid );
  }
  qCDebug( lcCore ) << qPrintable( objectName() ) << "background wake:" << asked << "link(s) asked," << closed << "closed silent; one Announce, and"
                    << rows.size() << "saved address(es) of" << peers.size() << "peer(s) with no link announced to, then dialed if silent";
  emit broadcastRequested( SearchDistance::Near, ++m_searchAsk );
  announceThenDialSavedAddresses( rows );
  if( !m_backgroundWakeOpen )
    return;
  // Dialed already (no wait, or nothing to dial), or still waiting for the Announces' answers.
  m_backgroundWakeRoundOpen = true;
  if( m_knownAddressesAwaitingAnswer.isEmpty() )
    closeBackgroundWakeRound();
}

void Core::onBackgroundWakeDialsSettled()
{
  if( m_backgroundWakeOpen && m_backgroundWakeDialsAsked ) // an answer to an older question settles nothing earlier
    settleBackgroundWake( "probes answered or timed out, saved addresses dialed, no dial in flight" );
}

void Core::closeBackgroundWakeRound()
{
  if( !m_backgroundWakeOpen || !m_backgroundWakeRoundOpen )
    return;
  m_backgroundWakeRoundOpen = false;
  m_backgroundWakeDialsAsked = true;
  emit backgroundWakeDialsSettleRequested();
}

void Core::settleBackgroundWake( const char* why )
{
  if( !m_backgroundWakeOpen )
    return;
  m_backgroundWakeOpen = false;
  m_backgroundWakeRoundOpen = false;
  m_backgroundWakeDialsAsked = false;
  const qint64 elapsed_msecs = m_backgroundWakeClock.elapsed();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "background wake settled after" << elapsed_msecs << "ms (" << why << ") -- the CPU may sleep, held at most"
                    << m_wakeConfig.backgroundWakeHoldMsecs << "ms";
  emit backgroundWakeSettled( elapsed_msecs );
}


AnnounceCounter Core::takeBluetoothHelloCounter()
{
  bool persisted_ok = false;
  const quint32 persisted_high = mp_settings ? mp_settings->value( QLatin1String( c_bluetoothHelloEpochSettingsKey ) ).toUInt( &persisted_ok ) : 0;
  const AnnounceCounter counter( m_clockGuard.now().toSecsSinceEpoch(), persisted_ok ? persisted_high : 0 );
  if( mp_settings )
    mp_settings->setValue( QLatin1String( c_bluetoothHelloEpochSettingsKey ), counter.high() );
  return counter;
}

void Core::startBluetoothSearch( SearchAskedBy asked_by )
{
  if( isBluetoothTurnedOff() )
    return; // bluetoothSearchProblem() says it, for the whole run
  if( m_systemSuspended )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not searching over Bluetooth -- suspended since the Bye, until the resume";
    return;
  }
  renewBluetoothSearchPresence();
  m_bluetoothSearchUnderWay = true;
  noteDefaultChatTextLimit();
  emit bluetoothSearchRequested( asked_by );
}

void Core::stopBluetoothSearch()
{
  m_bluetoothSearchUnderWay = false;
  noteDefaultChatTextLimit();
  emit bluetoothSearchStopRequested();
}

void Core::searchNetworkUsers( std::optional<SearchDistance> distance )
{
  m_searchedNetwork.reset();
  emit broadcastRequested( distance.value_or( searchDistance() ), ++m_searchAsk );
}

void Core::startMulticastSearch()
{
  emit multicastSearchRequested();
}

void Core::stopMulticastSearch()
{
  emit multicastSearchStopRequested();
}

void Core::searchUsers( SearchAskedBy asked_by, bool by_network, bool by_bluetooth, bool by_multicast, std::optional<SearchDistance> distance )
{
  by_bluetooth = by_bluetooth && !isBluetoothTurnedOff(); // nobody would ever say it is over: the search lasts as without it
  SmartSearchProgress::Windows windows;
  windows.minimum = static_cast<int>( ( NetworkDefaults::c_searchIntervalMs + 999 ) / 1000 );
  windows.bluetooth = static_cast<int>( ( m_announceConfig.bluetoothSearchMsecs + 999 ) / 1000 );
  windows.silence = c_searchSilenceTicks;
  m_searchProgress.start( asked_by != SearchAskedBy::Automatic, SearchMechanisms{ by_network, by_bluetooth, by_multicast }, windows,
                          distance.value_or( searchDistance() ), m_searchAsk + 1, reachableUserIds() );

  // After the window: a backend that refuses at once cuts it short.
  if( by_network )
  {
    setUnansweredRunAddresses( 0 ); // this search asks again: the last run's answer no longer stands
    searchNetworkUsers( distance );
  }
  if( by_bluetooth )
    startBluetoothSearch( asked_by );
  if( by_multicast )
    startMulticastSearch();
  emit searchStarted();
  publishSearchProgress();
}

void Core::searchAddedNetwork( const HostToContact& network, SearchAskedBy asked_by )
{
  SmartSearchProgress::Windows windows;
  windows.minimum = static_cast<int>( ( NetworkDefaults::c_searchIntervalMs + 999 ) / 1000 );
  windows.silence = c_searchSilenceTicks;
  const bool joins_wider = m_searchProgress.isNetworkRunning() && !m_searchProgress.progress().oneNetwork;
  m_searchProgress.start( asked_by != SearchAskedBy::Automatic, SearchMechanisms{ true, false, false }, windows, SearchDistance::Near, m_searchAsk + 1, reachableUserIds(), true );
  m_searchedNetwork = joins_wider ? std::nullopt : std::optional<HostToContact>( network );
  emit oneNetworkSearchRequested( network, ++m_searchAsk );
  emit searchStarted();
  publishSearchProgress();
}

void Core::onOwnSubnetRunEnded( int addresses, int answered )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "own-subnet run finished:" << addresses << "asked," << answered << "answered";
  setUnansweredRunAddresses( answered == 0 ? std::max( 0, addresses ) : 0 );
}

void Core::stopSearch()
{
  if( !m_searchProgress.isSearching() )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the search is stopped by whoever asked";
  applySearchDue( m_searchProgress.stop() );
  emit searchStopRequested();
  emit searchCompleted( true );
}

SearchProgress Core::searchProgress() const
{
  SearchProgress progress = m_searchProgress.progress();
  progress.foundUsers.removeIf( [ this ]( VNumber user_id )
  {
    const User user = m_userManager.findUser( user_id );
    return !user.isValid() || user.isHidden() || isUserBlocked( user.privateUuid() );
  } );
  return progress;
}

void Core::onSearchRunProgressed( const SearchRunProgress& run )
{
  if( !m_searchProgress.noteRun( run ) || run.phase != SearchRunProgress::Phase::NetworkChanged )
    return; // shown at the next tick
  if( m_searchedNetwork )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "another network during the search of" << qPrintable( m_searchedNetwork->toLine() ) << "-- asking it again from here";
    m_searchProgress.restartNetwork( SearchDistance::Near, m_searchAsk + 1 );
    emit oneNetworkSearchRequested( *m_searchedNetwork, ++m_searchAsk );
    return;
  }
  const SearchDistance distance = searchDistance();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "another network during the search -- asking it, distance" << static_cast<int>( distance );
  m_searchProgress.restartNetwork( distance, m_searchAsk + 1 );
  searchNetworkUsers( distance );
}

void Core::setUnansweredRunAddresses( int addresses )
{
  if( addresses == m_unansweredRunAddresses )
    return;
  m_unansweredRunAddresses = addresses;
  emit unansweredRunAddressesChanged();
}

void Core::searchUsersAgain()
{
  const SearchMechanisms mechanisms = searchMechanisms();
  if( !mechanisms.any() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "asked to search with every way off -- nothing to search";
    return;
  }
  searchUsers( SearchAskedBy::Person, mechanisms.network, mechanisms.bluetooth, mechanisms.multicast );
}

void Core::applySearchDue( const SmartSearchProgress::Due& due )
{
  if( due.stopBluetooth )
    stopBluetoothSearch();
  if( due.stopMulticast )
    stopMulticastSearch();
  publishSearchProgress();
  if( due.finished )
    emit searchCompleted( false );
}

void Core::publishSearchProgress()
{
  if( m_publishedSearchProgress == m_searchProgress.progress() )
    return;
  m_publishedSearchProgress = m_searchProgress.progress();
  emit searchProgressChanged();
}

QSet<VNumber> Core::reachableUserIds() const
{
  QSet<VNumber> user_ids;
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( ( user.status() == User::Online || announcedRelayHopFor( user.id() ) != ID_INVALID ) && !user.isHidden() && !isUserBlocked( user.privateUuid() ) )
      user_ids.insert( user.id() );
  }
  return user_ids;
}

void Core::blockNetworkAddress( const NetworkAddress& blocked_address )
{
  if( !m_blockedNetworkAddresses.contains( blocked_address ) )
    m_blockedNetworkAddresses.append( blocked_address );
  emit addedAddressesChanged();
  emit blockAddressRequested( blocked_address );
}

void Core::unblockNetworkAddress( const NetworkAddress& blocked_address )
{
  m_blockedNetworkAddresses.removeAll( blocked_address );
  emit addedAddressesChanged();
  emit unblockAddressRequested( blocked_address );
}

bool Core::useNetworkPassword() const
{
  if( m_networkPasswordOverride )
    return true;
  return mp_settings ? NetworkPasswordStore::isEnabled( *mp_settings ) : false;
}

void Core::setUseNetworkPassword( bool use_network_password )
{
  if( !mp_settings )
    return;

  NetworkPasswordStore::setEnabled( *mp_settings, use_network_password );
}

bool Core::useBonjour() const
{
  return mp_settings ? mp_settings->value( c_useBonjourSettingsKey, NetworkDefaults::c_useBonjourByDefault ).toBool() : NetworkDefaults::c_useBonjourByDefault;
}

bool Core::setUseBonjour( bool enabled )
{
  if( !mp_settings || enabled == useBonjour() )
    return false;

  mp_settings->setValue( c_useBonjourSettingsKey, enabled );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "Bonjour discovery" << ( enabled ? "enabled" : "disabled" );
  emit bonjourEnabledChanged( enabled );
  return true;
}

bool Core::preferIPv6() const
{
  return mp_settings ? mp_settings->value( c_preferIPv6SettingsKey, NetworkDefaults::c_preferIPv6ByDefault ).toBool() : NetworkDefaults::c_preferIPv6ByDefault;
}

bool Core::setPreferIPv6( bool prefer_ipv6 )
{
  if( !mp_settings || prefer_ipv6 == preferIPv6() )
    return false;

  mp_settings->setValue( c_preferIPv6SettingsKey, prefer_ipv6 );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "now prefers" << ( prefer_ipv6 ? "IPv6" : "IPv4" ) << "when a peer is reachable over both";
  emit preferIPv6Changed( prefer_ipv6 );
  return true;
}

SearchDistance Core::searchDistance() const
{
  if( !mp_settings )
    return SearchDistance::Near;
  bool ok = false;
  const int stored = mp_settings->value( c_searchDistanceSettingsKey, 0 ).toInt( &ok );
  if( !ok || stored < 0 || stored >= static_cast<int>( SearchDistance::NumSearchDistances ) )
    return SearchDistance::Near;
  return static_cast<SearchDistance>( stored );
}

bool Core::setSearchDistance( SearchDistance distance )
{
  if( !mp_settings || distance >= SearchDistance::NumSearchDistances || distance == searchDistance() )
    return false;

  mp_settings->setValue( c_searchDistanceSettingsKey, static_cast<int>( distance ) );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "searches at distance" << static_cast<int>( distance ) << "from now on";
  emit searchDistanceChanged( distance );
  return true;
}

SearchMechanisms Core::searchMechanisms() const
{
  SearchMechanisms mechanisms = storedSearchMechanisms();
  mechanisms.bluetooth = mechanisms.bluetooth && !isBluetoothTurnedOff();
  return mechanisms;
}

SearchMechanisms Core::storedSearchMechanisms() const
{
  SearchMechanisms mechanisms;
  if( !mp_settings )
    return mechanisms;
  mechanisms.network = mp_settings->value( c_searchByNetworkSettingsKey, mechanisms.network ).toBool();
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  mechanisms.bluetooth = mp_settings->value( c_searchByBluetoothSettingsKey, mechanisms.bluetooth ).toBool();
#else
  if( mp_settings->value( c_searchByBluetoothChosenSettingsKey, false ).toBool() )
    mechanisms.bluetooth = mp_settings->value( c_searchByBluetoothSettingsKey, mechanisms.bluetooth ).toBool();
  else
    mechanisms.bluetooth = m_bluetoothAdapterPowered;
#endif
  mechanisms.multicast = mp_settings->value( c_searchByMulticastSettingsKey, mechanisms.multicast ).toBool();
  return mechanisms;
}

bool Core::setSearchMechanisms( const SearchMechanisms& asked )
{
  const SearchMechanisms current = searchMechanisms();
  SearchMechanisms mechanisms = asked;
  if( isBluetoothTurnedOff() )
    mechanisms.bluetooth = false; // as current: the choice kept is not written over
  if( !mp_settings || mechanisms == current )
    return false;

  if( mechanisms.network != current.network )
    mp_settings->setValue( c_searchByNetworkSettingsKey, mechanisms.network );
  if( mechanisms.bluetooth != current.bluetooth )
  {
    mp_settings->setValue( c_searchByBluetoothSettingsKey, mechanisms.bluetooth );
    mp_settings->setValue( c_searchByBluetoothChosenSettingsKey, true );
  }
  if( mechanisms.multicast != current.multicast )
    mp_settings->setValue( c_searchByMulticastSettingsKey, mechanisms.multicast );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "searches from now on by network" << mechanisms.network
                    << "-- by Bluetooth" << mechanisms.bluetooth << "-- by multicast" << mechanisms.multicast;
  emit searchMechanismsChanged();
  return true;
}

void Core::setBluetoothAdapterPowered( bool powered )
{
  if( powered == m_bluetoothAdapterPowered )
    return;
  const bool was_searching_by_bluetooth = searchMechanisms().bluetooth;
  m_bluetoothAdapterPowered = powered;
  if( searchMechanisms().bluetooth == was_searching_by_bluetooth )
    return;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "the Bluetooth adapter is" << ( powered ? "on" : "off" ) << "-- never chosen, searches"
                    << ( powered ? "with" : "without" ) << "Bluetooth from now on";
  emit searchMechanismsChanged();
}

QByteArray Core::networkPassword() const
{
  if( m_networkPasswordOverride )
    return *m_networkPasswordOverride;
  const QByteArray password = mp_secretStore ? NetworkPasswordStore::load( *mp_secretStore ) : QByteArray();
  m_networkPasswordSaved = !password.isEmpty();
  return password;
}

bool Core::hasNetworkPassword() const
{
  return isNetworkPasswordApplied() && !networkPassword().isEmpty();
}

bool Core::isNetworkPasswordApplied() const
{
  return m_networkPasswordOverride || OfficeSwitches::passwordApplies( officeFacts() );
}

bool Core::isNetworkPasswordMissing() const
{
  if( m_networkPasswordOverride || !mp_secretStore || !isNetworkPasswordApplied() )
    return false;
  bool unreadable = false;
  return NetworkPasswordStore::load( *mp_secretStore, &unreadable ).isEmpty() && !unreadable;
}

bool Core::isNetworkPasswordUnreadable() const
{
  if( m_networkPasswordOverride || !mp_secretStore || !isNetworkPasswordApplied() )
    return false;
  bool unreadable = false;
  (void)NetworkPasswordStore::load( *mp_secretStore, &unreadable );
  return unreadable;
}

void Core::setNetworkPasswordOverride( const QByteArray& password )
{
  if( password.isEmpty() )
  {
    m_networkPasswordOverride.reset();
    forgetCirclesHeard();
    return;
  }

  m_networkPasswordOverride = password;
  forgetCirclesHeard();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "uses this run's own network password (--network-password-file), never stored";
}

bool Core::isNetworkPasswordOverridden() const noexcept
{
  return m_networkPasswordOverride.has_value();
}

bool Core::setNetworkPassword( const QString& password )
{
  if( !mp_secretStore )
    return false;

  NetworkPasswordStore::removeMasterKey( *mp_secretStore ); // the next start derives the new one, on its transport thread
  if( NetworkPasswordStore::save( *mp_secretStore, password.trimmed().toUtf8() ) )
  {
    m_networkPasswordSaved = !password.trimmed().isEmpty();
    return true;
  }
  qCWarning( lcCore ) << qPrintable( objectName() ) << "could not save the network password in the secret store -- nothing changed";
  return false;
}

QByteArray Core::networkMasterKey() const
{
  if( m_networkPasswordOverride || !mp_secretStore || !hasNetworkPassword() )
    return QByteArray();
  bool unreadable = false;
  const QByteArray master = NetworkPasswordStore::loadMasterKey( *mp_secretStore, networkPassword(), &unreadable );
  if( unreadable && !m_networkMasterKeyProblemLogged )
  {
    m_networkMasterKeyProblemLogged = true;
    qCWarning( lcCore ) << qPrintable( objectName() ) << "could not read the kept key of the network password -- each start derives it again";
  }
  return master;
}

QByteArray Core::listenOnlyNetworkMasterKey() const
{
  if( m_networkPasswordOverride || !mp_secretStore || isNetworkPasswordApplied() )
    return QByteArray();
  const QByteArray password = networkPassword();
  if( password.isEmpty() )
    return QByteArray();
  bool unreadable = false;
  return NetworkPasswordStore::loadMasterKey( *mp_secretStore, password, &unreadable );
}

void Core::keepNetworkMasterKey( const QByteArray& master_key, const QByteArray& check )
{
  if( m_networkPasswordOverride || !mp_secretStore || !hasNetworkPassword() )
    return; // an override is never stored, and its master no more
  const QByteArray password = networkPassword();
  if( check != NetworkPasswordStore::masterKeyCheck( password ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not keeping a network key derived from a password no longer saved";
    return;
  }
  if( !NetworkPasswordStore::saveMasterKey( *mp_secretStore, password, master_key ) && !m_networkMasterKeyProblemLogged )
  {
    m_networkMasterKeyProblemLogged = true;
    qCWarning( lcCore ) << qPrintable( objectName() ) << "could not keep the key of the network password -- each start derives it again";
  }
}

void Core::restartNetworkServices()
{
  forgetCirclesHeard(); // the restart may raise or lower the wall
  emit networkRestartRequested();
}

void Core::forgetCirclesHeard()
{
  m_outOfSightRedials.clear(); // learned without a password, or under the one before
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );

  const QList<QUuid> heard = m_circlesHeard.uuids();
  for( const QUuid& uuid : heard )
    m_circlesHeard.forget( uuid );
  if( !heard.isEmpty() )
    judgeSightAgain();
}

void Core::setMinimumPasswordProtection( std::optional<SmartPasswordProtection::Level> minimum )
{
  if( m_minimumPasswordProtection == minimum )
    return;
  m_minimumPasswordProtection = minimum;
  emit minimumPasswordProtectionChanged();
}

bool Core::isNetworkPasswordBelowMinimum( bool use_network_password, const QString& password ) const
{
  if( !use_network_password || !m_minimumPasswordProtection )
    return false;
  return static_cast<int>( SmartPasswordProtection::assess( password.trimmed() ) ) < static_cast<int>( *m_minimumPasswordProtection );
}

bool Core::updateNetworkPassword( bool use_network_password, const QString& password, bool* out_not_saved )
{
  if( out_not_saved != nullptr )
    *out_not_saved = false;
  const bool previous_use_network_password = useNetworkPassword();
  const QByteArray previous_password = networkPassword();
  const QByteArray new_password = password.trimmed().toUtf8();

  const bool changed = ( use_network_password != previous_use_network_password ) || ( new_password != previous_password );
  if( !changed )
    return false;
  if( m_officeLocked && !use_network_password )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refuses to stop using the network password: the administrator locks Office on -- nothing changed";
    return false;
  }
  if( isNetworkPasswordBelowMinimum( use_network_password, password ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refuses a network password below the administrator's minimum ([Network] MinimumPasswordProtection) -- nothing changed";
    return false;
  }

  // The explicit change wins over this run's override, and is saved as
  // ever: compared with the saved values now, not with the override's.
  if( m_networkPasswordOverride )
  {
    m_networkPasswordOverride.reset();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "drops this run's own network password for an explicit change";
  }

  // **The password first, the switch after**: a store that refuses the write leaves both as they were, and the
  // person is told -- never the switch on with nothing behind it.
  if( new_password != networkPassword() && !setNetworkPassword( password ) )
  {
    if( out_not_saved != nullptr )
      *out_not_saved = true;
    return false;
  }
  if( use_network_password != useNetworkPassword() )
    setUseNetworkPassword( use_network_password );

  restartNetworkServices(); // live-applies it -- see that method's own doc comment
  return true;
}

bool Core::isUserBlocked( const QUuid& user_uuid ) const
{
  return m_blockedUsers.contains( user_uuid );
}

void Core::blockUser( VNumber user_id, BlockOptions options )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.isLocal() )
    return;

  const QUuid user_uuid = user.privateUuid();
  if( m_blockedUsers.contains( user_uuid ) )
    return; // already blocked

  if( options.testFlag( BlockOption::RemoveFromGroups ) )
  {
    const QList<Group> groups = m_groupManager.customGroups();
    for( const Group& group : groups )
    {
      if( group.isAdministeredHereWith( user_id ) )
        (void)takeOutOfGroup( group.id(), user_id ); // never announced to who is being blocked
    }
  }

  m_outOfSightRedials.forget( user_uuid );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );

  BlockedUser blocked_user;
  blocked_user.userUuid = user_uuid;
  blocked_user.displayName = user.profile().displayName();
  blocked_user.firstName = user.profile().firstName();
  blocked_user.lastName = user.profile().lastName();
  blocked_user.blockedAt = m_clockGuard.nowUtc();

  m_blockedUsers.insert( user_uuid, blocked_user );
  emit blockedUserPersistRequested( blocked_user );
  // **No longer a contact nor a favourite, by hand**: no rule of the
  // administrator's and no network brings either back, and unblocking does
  // not either -- the person adds them again. The keys stay pinned: they
  // are what recognises the one blocked.
  (void)setUserRelationship( user_id, User::Discovered );
  (void)setUserFavorite( user_id, false );

  // Hidden, and blocked from their archived chat: shown again, or they would
  // be missing under Blocked, the one place to unblock them from.
  User shown = m_userManager.findUser( user_id );
  if( shown.isHidden() )
  {
    shown.setHiddenSinceActiveDay( 0 );
    m_userManager.setUser( shown );
    emit userUpdated( user_id );
    if( !isChatArchivedByHand( user_id ) )
      emit chatArchivedChanged( user_id, false );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "blocked user id" << user_id << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) );

  // Only closes a connection that exists *right now* -- resolveIncomingPeerIdentity()'s
  // own check above is what stops this peer from ever reconnecting again.
  emit disconnectPeerRequested( user_id );
  forgetNearby( user );
  renewWhoRecognisesMe(); // their slot goes now, not at the next rotation
  if( options.testFlag( BlockOption::EmptyKeptData ) )
    emptyKeptDataOf( user_id );
  emit userBlockedChanged( user_uuid, true );
}

void Core::emptyKeptDataOf( VNumber user_id )
{
  (void)clearChat( user_id );
  User user = m_userManager.findUser( user_id );
  UserProfile& profile = user.profile();
  profile.setBirthDate( QDate() );
  profile.setEmail( QString() );
  profile.setPhoneNumber( QString() );
  profile.setLocation( QString() );
  profile.setInfo( QString() );
  profile.setDetailsLastModified( QDateTime() );
  user.setAvatar( UserAvatar() );
  m_userManager.setUser( user );
  emit userUpdated( user_id );
}

void Core::unblockUser( const QUuid& user_uuid )
{
  if( m_blockedUsers.remove( user_uuid ) == 0 )
    return; // wasn't blocked

  emit blockedUserRemovalRequested( user_uuid );

  // Their days went on counting while blocked: from today again, or the next
  // inactive-user sweep would take them at once.
  User user = m_userManager.findUserByUuid( user_uuid );
  if( user.isValid() && user.lastSeenActiveDay() != m_activeDayCalendar.today() )
  {
    user.setLastSeenActiveDay( m_activeDayCalendar.today() );
    m_userManager.setUser( user );
    emit userUpdated( user.id() );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "unblocked user" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) );
  emit userBlockedChanged( user_uuid, false );
}

QList<BlockedUser> Core::blockedUsers() const
{
  QList<BlockedUser> result = m_blockedUsers.values();
  std::sort( result.begin(), result.end(), []( const BlockedUser& a, const BlockedUser& b ) { return a.blockedAt > b.blockedAt; } );
  return result;
}

void Core::loadSavedBlockedUsers( const QList<BlockedUser>& blocked_users )
{
  for( const BlockedUser& blocked_user : blocked_users )
    m_blockedUsers.insert( blocked_user.userUuid, blocked_user );
}

bool Core::connectToKnownAddress( const NetworkAddress& network_address )
{
  if( !m_networkStarted )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused a dial to" << qPrintable( network_address.toString() ) << "-- the network is not started";
    return false;
  }

  emit directConnectRequested( network_address, DialReason::Manual );
  return true;
}

bool Core::connectToHost( const HostEndpoint& endpoint )
{
  if( !m_networkStarted )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refused a dial to" << qPrintable( endpoint.toString() ) << "-- the network is not started";
    return false;
  }

  emit hostConnectRequested( endpoint, DialReason::Manual );
  return true;
}

void Core::onPeerLinkJoined( VNumber user_id, const NetworkAddress& network_address, bool via_discovery, bool dialed_for_unicast_announce,
                             const QString& dialed_host_name, bool dialed_by_hand )
{
  // A peer not admitted saves nothing: the address its first link
  // brought is saved on its admission. One refused closes this link too.
  const User user = m_userManager.findUser( user_id );
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  const auto joined = std::ranges::find( links, network_address, &PeerLink::remoteAddress );
  const SightPeer peer{ user_id, joined != links.end() ? linkKeyOf( user, *joined ) : sightKeyOf( user ) };
  if( m_pendingSight.contains( peer ) )
  {
    if( m_pendingSight.isRefused( peer ) )
    {
      // **Our declaration on this link too, before its Bye**: of two dialed at once the first took it away with it,
      // and a peer whose row went with that link has nothing else to dial us again by (OutOfSightRedials).
      sendSightDeclaration( peer );
      awaitSight( peer );
    }
    return;
  }

  if( user.isValid() )
    persistKnownAddress( user, network_address, via_discovery, dialed_for_unicast_announce, dialed_host_name, dialed_by_hand );
}

void Core::persistKnownAddress( const User& user, const NetworkAddress& network_address, bool via_discovery, bool dialed_for_unicast_announce,
                                const QString& dialed_host_name, bool dialed_by_hand )
{
  if( via_discovery && !dialed_for_unicast_announce )
    return;
  if( !isShareableAddress( network_address ) )
    return;
  if( m_connectionTestRunner.isTestDialOf( network_address ) )
    return; // a connection test's link: Add this user saves it, by hand

  KnownAddress known_address;
  known_address.userUuid = user.privateUuid();
  known_address.networkAddress = network_address;
  known_address.lastConnectedAt = m_clockGuard.nowUtc();
  known_address.hostName = dialed_host_name;
  known_address.origin = dialed_by_hand ? KnownAddress::Origin::ByHand : KnownAddress::Origin::Learned;
  // The resident copy a background wake reads, kept as the database keeps its row.
  const auto saved = std::ranges::find_if( m_savedKnownAddresses, [ &known_address ]( const KnownAddress& row )
  {
    return row.userUuid == known_address.userUuid && row.networkAddress == known_address.networkAddress;
  } );
  if( saved == m_savedKnownAddresses.end() )
    m_savedKnownAddresses.append( known_address );
  else
  {
    const KnownAddress::Origin kept_origin = saved->origin == KnownAddress::Origin::ByHand ? KnownAddress::Origin::ByHand : known_address.origin;
    *saved = known_address;
    saved->origin = kept_origin; // never lowered once by hand
  }
  emit knownAddressPersistRequested( known_address );
}

void Core::loadSavedKnownAddresses( const QList<KnownAddress>& known_addresses )
{
  m_savedKnownAddresses = known_addresses;
  QList<KnownAddress> rows;
  for( const KnownAddress& known_address : known_addresses )
  {
    if( !m_userManager.findUserByUuid( known_address.userUuid ).isValid() )
      continue; // never actually met this peer under this uuid (yet) -- nothing to dial proactively

    if( isUserBlocked( known_address.userUuid ) )
      continue; // no point dialing a peer resolveIncomingPeerIdentity() will immediately refuse anyway

    rows.append( known_address );
  }
  announceThenDialSavedAddresses( rows );
}

void Core::announceThenDialSavedAddresses( const QList<KnownAddress>& rows )
{
  if( rows.isEmpty() )
    return;

  emit savedAddressesAnnounceRequested( rows );

  const int wait_msecs = m_dialConfig.knownAddressDialWaitMsecs;
  if( wait_msecs <= 0 )
  {
    dialKnownAddresses( rows );
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "announces to" << rows.size() << "saved address(es) first; dials who did not answer"
                    << wait_msecs << "ms after the last of those Announces left";
  m_knownAddressesAwaitingAnswer = rows;
  m_knownAddressesAwaitedGeneration = m_knownAddressWaitGeneration;
  m_knownAddressWaitRunning = false;
}

void Core::onSavedAddressesAnnounced()
{
  if( m_knownAddressesAwaitedGeneration != m_knownAddressWaitGeneration || !m_networkStarted )
    return; // the network thread that announced is gone
  if( m_knownAddressWaitRunning || m_knownAddressesAwaitingAnswer.isEmpty() )
    return; // a later round's run, or nothing waits

  m_knownAddressWaitRunning = true;
  const quint64 generation = m_knownAddressWaitGeneration;
  QTimer::singleShot( m_dialConfig.knownAddressDialWaitMsecs, this, [ this, generation ]() { dialUnansweredKnownAddresses( generation ); } );
}

void Core::onSavedAddressesNotAnnounced( const QList<KnownAddress>& rows )
{
  if( m_knownAddressesAwaitedGeneration != m_knownAddressWaitGeneration || !m_networkStarted )
    return; // the network thread that announced is gone

  QList<KnownAddress> not_announced;
  for( const KnownAddress& row : rows )
  {
    const auto held = std::ranges::find_if( m_knownAddressesAwaitingAnswer, [ &row ]( const KnownAddress& awaited )
    {
      return awaited.userUuid == row.userUuid && awaited.networkAddress == row.networkAddress && awaited.hostName == row.hostName;
    } );
    if( held == m_knownAddressesAwaitingAnswer.end() )
      continue; // already dialed, or never waited for
    not_announced.append( *held );
    m_knownAddressesAwaitingAnswer.erase( held );
  }
  if( not_announced.isEmpty() )
    return;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "dials" << not_announced.size() << "saved address(es) at once: no Announce can reach them";
  dialKnownAddresses( not_announced );
  if( m_knownAddressesAwaitingAnswer.isEmpty() )
    closeBackgroundWakeRound(); // every row dialed: no answer left to wait for
}

void Core::dialUnansweredKnownAddresses( quint64 generation )
{
  if( generation != m_knownAddressWaitGeneration || !m_networkStarted )
    return; // the network thread that announced is gone

  const QList<KnownAddress> rows = std::exchange( m_knownAddressesAwaitingAnswer, {} );
  QList<KnownAddress> unanswered;
  for( const KnownAddress& row : rows )
  {
    const User user = m_userManager.findUserByUuid( row.userUuid );
    if( !user.isValid() || isUserBlocked( row.userUuid ) )
      continue;

    // Answered only by a link. **Deliberately not by its Announce heard**:
    // the discovery dial that Announce started may fail, and is never
    // retried -- this row's dial joins it instead (one dial, retried).
    if( m_networkReachableUsers.contains( user.id() ) )
    {
      m_networkStats.noteKnownAddressDialSkipped();
      continue;
    }
    unanswered.append( row );
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "dials" << unanswered.size() << "of" << rows.size() << "saved address(es): the others are linked";
  dialKnownAddresses( unanswered );
  closeBackgroundWakeRound();
}

void Core::dialKnownAddresses( const QList<KnownAddress>& rows )
{
  // A name is dialed once whatever number of addresses it once resolved to:
  // what it resolves to today is the one that counts.
  QSet<QString> dialed_host_names;
  for( const KnownAddress& known_address : rows )
  {
    if( isKnownOutOfSight( known_address.userUuid ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "does not dial the saved address of" << qPrintable( known_address.userUuid.toString( QUuid::WithoutBraces ) )
                         << "-- out of sight of our circles";
      m_networkStats.noteDialWithheldOutOfSight();
      continue;
    }
    if( known_address.hostName.isEmpty() )
    {
      emit directConnectRequested( known_address.networkAddress, DialReason::KnownAddress );
      continue;
    }

    HostEndpoint endpoint;
    endpoint.host = known_address.hostName;
    endpoint.port = known_address.networkAddress.hostPort();
    const QString key = endpoint.toString().toLower();
    if( dialed_host_names.contains( key ) )
      continue;
    dialed_host_names.insert( key );
    emit hostConnectRequested( endpoint, DialReason::KnownAddress );
  }
}

void Core::setLocalListenPort( quint16 listen_port )
{
  if( m_localListenPort == listen_port )
    return;

  m_localListenPort = listen_port;
  emit localListenPortChanged();
}

void Core::onNetworkListeningStarted( quint16 listen_port )
{
  setLocalListenPort( listen_port );
  refreshLocalLanEndpoints(); // the port is in every endpoint

  if( mp_settings )
    ListenPortStore::save( *mp_settings, listen_port );
}

void Core::raiseSystemNotification( const TranslatableText& text )
{
  emit notificationRaised( Notification( Notification::Type::System, text ) );
}

void Core::reportDatabaseAvailability( bool unavailable, DatabaseOpenFailure open_failure )
{
  const DatabaseOpenFailure failure = unavailable ? open_failure : DatabaseOpenFailure::None; // meaningless, and never reported, once available again
  const bool changed = ( m_databaseUnavailable != unavailable ) || ( m_databaseOpenFailure != failure );
  const bool after_retry = std::exchange( m_databaseRetryPending, false );

  m_databaseUnavailable = unavailable;
  m_databaseOpenFailure = failure;

  if( changed )
    emit databaseAvailabilityChanged();
  if( after_retry && failure != DatabaseOpenFailure::None )
    emit databaseRetryRefused();
}

DatabaseOpenFailure Core::databaseOpenFailure() const noexcept
{
  return m_databaseOpenFailure;
}

bool Core::isDatabaseUnavailable() const noexcept
{
  return m_databaseUnavailable;
}

bool Core::isDatabaseWrongPassword() const noexcept
{
  return m_databaseOpenFailure == DatabaseOpenFailure::WrongPassword;
}

void Core::reportIdentityAvailability( bool unavailable )
{
  if( m_identityUnavailable == unavailable )
    return;

  m_identityUnavailable = unavailable;
  emit identityAvailabilityChanged();
}

bool Core::isIdentityUnavailable() const noexcept
{
  return m_identityUnavailable;
}

void Core::reportDataFolderWritable( const QString& folder, bool writable )
{
  // A writable folder at every start is no news; another unwritable one is.
  const bool changed = ( m_dataFolderUnwritable == writable ) || ( !writable && m_dataFolderChecked != folder );

  m_dataFolderChecked = folder;
  m_dataFolderUnwritable = !writable;
  if( changed )
    emit dataFolderAccessChanged();
}

bool Core::isDataFolderUnwritable() const noexcept
{
  return m_dataFolderUnwritable;
}

void Core::reportDataFolderPrivate( bool is_private )
{
  if( m_dataFolderNotPrivate == !is_private )
    return;

  m_dataFolderNotPrivate = !is_private;
  emit dataFolderPrivacyChanged();
}

bool Core::isDataFolderNotPrivate() const noexcept
{
  return m_dataFolderNotPrivate;
}

void Core::reportMasterKeptWithData( bool kept_with_data )
{
  if( m_masterKeptWithData == kept_with_data )
    return;

  m_masterKeptWithData = kept_with_data;
  emit dataFolderPrivacyChanged();
}

bool Core::isMasterKeptWithData() const noexcept
{
  return m_masterKeptWithData;
}

void Core::reportMasterWithoutKeyring( bool without_keyring )
{
  if( m_masterWithoutKeyring == without_keyring )
    return;

  m_masterWithoutKeyring = without_keyring;
  emit dataFolderPrivacyChanged();
}

bool Core::isMasterWithoutKeyring() const noexcept
{
  return m_masterWithoutKeyring;
}

void Core::reportOtherPasswordHosts( const QStringList& hosts )
{
  if( m_otherPasswordHosts == hosts )
    return;

  m_otherPasswordHosts = hosts;
  // **Said only here and in the console's status**: the evidence the Users list's offers will weigh.
  qCInfo( lcCore ) << qPrintable( objectName() ) << "computers heard under another network password:" << ( hosts.isEmpty() ? QStringLiteral( "none" ) : hosts.join( QStringLiteral( ", " ) ) );
  emit otherPasswordHostsChanged();
}

const QStringList& Core::otherPasswordHosts() const noexcept
{
  return m_otherPasswordHosts;
}

void Core::reportOwnPasswordHosts( const QStringList& hosts )
{
  if( m_ownPasswordHosts == hosts )
    return;

  m_ownPasswordHosts = hosts;
  qCInfo( lcCore ) << qPrintable( objectName() ) << "computers heard under our saved network password, not applied:" << ( hosts.isEmpty() ? QStringLiteral( "none" ) : hosts.join( QStringLiteral( ", " ) ) );
  emit ownPasswordHostsChanged();
}

const QStringList& Core::ownPasswordHosts() const noexcept
{
  return m_ownPasswordHosts;
}

void Core::reportLocalNetworkUnreachable( bool unreachable )
{
  if( m_localNetworkUnreachable == unreachable )
    return;

  m_localNetworkUnreachable = unreachable;
  emit localNetworkUnreachableChanged();
}

bool Core::isLegacyOwnProfileSeen() const noexcept
{
  return m_legacyOwnProfileSeen;
}

bool Core::isLocalNetworkUnreachable() const noexcept
{
  return m_localNetworkUnreachable;
}

void Core::recheckLocalNetwork()
{
  if( m_localNetworkUnreachable )
    emit localNetworkRecheckRequested();
}

void Core::setSecretStoreIsFile( bool is_file ) noexcept
{
  m_secretStoreIsFile = is_file;
}

void Core::setDataFolderReadOnly( bool read_only ) noexcept
{
  m_dataFolderReadOnly = read_only;
}

bool Core::isDataFolderReadOnly() const noexcept
{
  return m_dataFolderReadOnly;
}

void Core::syncSettings()
{
  if( !mp_settings )
    return;
  mp_settings->sync();
  checkSettingsFileWritable();
}

void Core::checkSettingsFileWritable()
{
  m_ticksSinceSettingsCheck = 0;
  // Where nothing is meant to be written, or the folder's own banner
  // already says why nothing is: no second banner.
  const bool unwritable = mp_settings && !m_dataFolderReadOnly && !m_dataFolderUnwritable && !mp_settings->isWritable();
  if( unwritable == m_settingsFileUnwritable )
    return;
  m_settingsFileUnwritable = unwritable;
  if( unwritable )
  {
    m_settingsFileChecked = mp_settings->fileName();
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the settings file" << qPrintable( LogText::ownPath( m_settingsFileChecked ) )
                        << "is read-only: a changed setting lasts only until this run ends";
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the settings file can be written again";
  }
  emit settingsFileAccessChanged();
}

bool Core::isSettingsFileUnwritable() const noexcept
{
  return m_settingsFileUnwritable;
}

QString Core::settingsFileChecked() const
{
  return m_settingsFileChecked;
}

QSettings* Core::writableSettings() const noexcept
{
  return m_dataFolderReadOnly ? Q_NULLPTR : mp_settings;
}

void Core::reportDatabasePasswordUnsaved( const QString& folder )
{
  const bool was_unsaved = std::exchange( m_databasePasswordUnsaved, true );
  if( m_secretStoreIsFile )
    reportDataFolderWritable( folder, false );
  else if( !was_unsaved )
    emit databaseAvailabilityChanged();
}

bool Core::isDatabasePasswordUnsaved() const noexcept
{
  return m_databasePasswordUnsaved;
}

bool Core::isDatabasePasswordUnsavedInKeyring() const noexcept
{
  return m_databasePasswordUnsaved && !m_secretStoreIsFile;
}

void Core::reportDatabasePasswordUnreadable( const QString& folder )
{
  const bool was_unreadable = std::exchange( m_databasePasswordUnreadable, true );
  if( m_secretStoreIsFile )
    reportDataFolderWritable( folder, false );
  else if( !was_unreadable )
    emit databaseAvailabilityChanged();
}

bool Core::isDatabasePasswordUnreadable() const noexcept
{
  return m_databasePasswordUnreadable;
}

bool Core::isDatabasePasswordUnreadableInKeyring() const noexcept
{
  return m_databasePasswordUnreadable && !m_secretStoreIsFile;
}

void Core::reportNetworkStartProblem( NetworkStartProblem problem, quint16 discovery_port )
{
  const quint16 port = problem == NetworkStartProblem::DiscoveryPortBusy ? discovery_port : quint16( 0 );
  if( m_networkStartProblem == problem && m_networkStartProblemPort == port )
    return;

  m_networkStartProblem = problem;
  m_networkStartProblemPort = port;
  emit networkStartProblemChanged();
}

quint16 Core::networkStartProblemPort() const noexcept
{
  return m_networkStartProblemPort;
}

NetworkStartProblem Core::networkStartProblem() const noexcept
{
  return m_networkStartProblem;
}

void Core::setPreviousExitReason( const QString& reason )
{
  m_previousExitReason = reason;
}

const QString& Core::previousExitReason() const noexcept
{
  return m_previousExitReason;
}

void Core::setLastRunReport( const QString& file_name, const QString& kind )
{
  m_lastRunReportFile = file_name;
  m_lastRunReportKind = kind;
}

const QString& Core::lastRunReportFile() const noexcept
{
  return m_lastRunReportFile;
}

const QString& Core::lastRunReportKind() const noexcept
{
  return m_lastRunReportKind;
}

void Core::turnBluetoothOff( BluetoothSearchProblem why )
{
  if( isBluetoothTurnedOff() || !BluetoothTurnedOff::isReason( why ) )
    return;
  m_bluetoothSearchProblem = why;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "Bluetooth is turned off in this BeeBEEP" << ( why == BluetoothSearchProblem::TurnedOffByAdministrator ? "by the administrator's beebeep.rc:"
                                                                                                                       : why == BluetoothSearchProblem::TurnedOffByPerson ? "by the person:" : "on this system:" )
                     << "nothing of it is started, and the person's choices about it stay as they are";
  emit bluetoothSearchProblemChanged();
  emit searchMechanismsChanged(); // both read as off from now on
  emit bluetoothAlwaysOnSettingsChanged();
  m_bluetoothSearchUnderWay = false;
  noteDefaultChatTextLimit();
}

bool Core::isBluetoothTurnedOff() const noexcept
{
  return BluetoothTurnedOff::isReason( m_bluetoothSearchProblem );
}

bool Core::isBluetoothUseLocked() const noexcept
{
  return isBluetoothTurnedOff() && m_bluetoothSearchProblem != BluetoothSearchProblem::TurnedOffByPerson;
}

void Core::reportBluetoothSearchProblem( BluetoothSearchProblem problem )
{
  if( isBluetoothTurnedOff() )
    return; // the reason stands: a late word of the thread that went is no news
  if( problem != BluetoothSearchProblem::None )
  {
    // The manager is no longer searching. A search begun with
    // startBluetoothSearch() alone has no window whose end would say so.
    m_bluetoothSearchUnderWay = false;
    noteDefaultChatTextLimit();
    applySearchDue( m_searchProgress.endBluetooth() );
  }

  if( m_bluetoothSearchProblem == problem )
    return;

  m_bluetoothSearchProblem = problem;
  emit bluetoothSearchProblemChanged();
}

BluetoothSearchProblem Core::bluetoothSearchProblem() const noexcept
{
  return m_bluetoothSearchProblem;
}

QString Core::dataFolderChecked() const
{
  return m_dataFolderChecked;
}

void Core::reportLowDiskSpace( bool writes_held )
{
  if( m_lowDiskSpace == writes_held )
    return;

  m_lowDiskSpace = writes_held;
  if( !writes_held )
    m_lowDiskOwnMessagesLost = false; // the hold is over: a new one starts with nothing lost
  emit lowDiskSpaceChanged();
}

bool Core::isLowDiskSpace() const noexcept
{
  return m_lowDiskSpace;
}

bool Core::isLowDiskOwnMessagesLost() const noexcept
{
  return m_lowDiskOwnMessagesLost;
}

bool Core::isSavedDataLoaded() const noexcept
{
  return m_savedDataLoaded;
}

const QString& Core::identityInUsePlace() const noexcept
{
  return m_identityInUseLastPlace;
}

bool Core::isIdentityInUseCopy() const noexcept
{
  return m_identityInUseIsCopy;
}

void Core::reportCacheUnavailable( bool unavailable )
{
  if( m_cacheUnavailable == unavailable )
    return;

  m_cacheUnavailable = unavailable;
  emit cacheAvailabilityChanged();
}

bool Core::isCacheUnavailable() const noexcept
{
  return m_cacheUnavailable;
}
