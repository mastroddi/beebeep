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

#include "ReachabilityLeaseTable.h"

#include <algorithm>

bool ReachabilityLeaseTable::Entry::hasClaims() const noexcept
{
  return !connectionClaims.isEmpty() || nearbyClaim.has_value() || meshClaim.has_value() || std::ranges::any_of( pairs, []( const Pair& pair ) { return pair.broadcastClaim.has_value(); } );
}

template <typename Predicate>
ReachabilityLeaseTable::Dropped ReachabilityLeaseTable::dropBroadcastClaims( Predicate drop )
{
  // Collected first, settled after: settle() may erase from m_entries.
  QList<std::pair<QUuid, bool>> touched;
  for( auto entry = m_entries.begin(); entry != m_entries.end(); ++entry )
  {
    const bool had_claims = entry->hasClaims();
    bool dropped = false;
    for( Pair& pair : entry->pairs )
    {
      if( pair.broadcastClaim.has_value() && drop( entry.key(), *pair.broadcastClaim ) )
      {
        pair.broadcastClaim.reset();
        dropped = true;
      }
    }
    if( !dropped )
      continue;

    // Bounded: of the pairs a uuid with no pin collected, one with nothing
    // left to claim goes -- all but the last, whose counter still stops a
    // replay (the network thread keeps its own for T anyway).
    while( entry->pairs.size() > 1 )
    {
      const auto empty_pair = std::ranges::find_if( entry->pairs, []( const Pair& pair ) { return !pair.broadcastClaim.has_value(); } );
      if( empty_pair == entry->pairs.end() )
        break;
      entry->pairs.erase( empty_pair );
    }
    touched.append( { entry.key(), had_claims } );
  }

  Dropped dropped;
  for( const auto& [ uuid, had_claims ] : touched )
  {
    dropped.touched.append( uuid );
    if( settle( uuid, had_claims ) )
      dropped.gone.append( uuid );
  }
  return dropped;
}

ReachabilityLeaseTable::Noted ReachabilityLeaseTable::noteAnnounce( const HeardAnnounce& heard, bool is_known, bool keys_pinned, const AnnounceConfig& config, qint64 now_msecs )
{
  const AnnouncePayload& announce = heard.announce;
  const QByteArray& signing_key = announce.signingPublicKey();

  // The counter first, before anything moves: a repeat or a replay changes nothing.
  const auto known_entry = m_entries.constFind( announce.uuid() );
  if( known_entry != m_entries.cend() )
  {
    const auto known_pair = std::ranges::find( known_entry->pairs, signing_key, &Pair::signingKey );
    if( known_pair != known_entry->pairs.cend() && announce.counter() <= known_pair->lastCounter )
      return Noted::Stale;
  }

  Entry& entry = m_entries[ announce.uuid() ];
  // The pin's own Announce only adds or renews a claim, so dropping the
  // other pairs here never takes the uuid's last claim with it.
  if( keys_pinned )
    entry.pairs.removeIf( [ &signing_key ]( const Pair& pair ) { return pair.signingKey != signing_key; } );

  auto pair = std::ranges::find( entry.pairs, signing_key, &Pair::signingKey );
  if( pair == entry.pairs.end() )
  {
    entry.pairs.append( Pair{ signing_key, 0, {} } );
    pair = std::prev( entry.pairs.end() );
  }
  pair->lastCounter = announce.counter();

  entry.isKnown = entry.isKnown || is_known;
  // The versions only from the pin's own Announce: an unpinned pair's are
  // anybody's word, and Core asks for an announced change only on pinned
  // keys.
  if( is_known && keys_pinned )
  {
    entry.profileVersion = announce.profileVersion();
    entry.avatarVersion = announce.avatarVersion();
    entry.hasVersions = true;
  }

  // **One claim per pair, where its last Announce was heard**: the sender
  // puts one datagram with one counter on each of its interfaces, and the
  // network thread passes on only the first copy (the others are stale), so
  // a second interface is never heard as such -- REACHABILITY 4.1.
  LeaseClaim claim;
  claim.source = LeaseClaim::Source::Broadcast;
  claim.address = heard.address;
  claim.interfaceIndex = heard.interfaceIndex;
  claim.expiresAtMsecs = broadcastExpiryMsecs( heard, config, now_msecs );
  claim.stretchPercent = stretchPercentFor( heard, config );
  pair->broadcastClaim = claim;
  return Noted::Accepted;
}

ReachabilityLeaseTable::Noted ReachabilityLeaseTable::noteOutOfSight( const AnnouncePayload& announce, bool* gone )
{
  if( gone != nullptr )
    *gone = false;
  const auto entry = m_entries.find( announce.uuid() );
  if( entry == m_entries.end() )
    return Noted::Accepted;
  const auto pair = std::ranges::find( entry->pairs, announce.signingPublicKey(), &Pair::signingKey );
  if( pair == entry->pairs.end() )
    return Noted::Accepted;
  if( announce.counter() <= pair->lastCounter )
    return Noted::Stale;

  const bool had_claims = entry->hasClaims();
  pair->lastCounter = announce.counter();
  pair->broadcastClaim.reset();
  const bool lost_last_claim = settle( announce.uuid(), had_claims );
  if( gone != nullptr )
    *gone = lost_last_claim;
  return Noted::Accepted;
}

qint64 ReachabilityLeaseTable::broadcastExpiryMsecs( const HeardAnnounce& heard, const AnnounceConfig& config, qint64 now_msecs )
{
  // Our bounds, never the sender's; a minimum above the maximum gives the maximum (AnnounceConfigStore warns about it).
  const qint64 clamped_secs = std::min<qint64>( std::max<qint64>( heard.announce.validitySecs(), config.validityMinSecs ), config.validityMaxSecs );
  return now_msecs + clamped_secs * 1000 * stretchPercentFor( heard, config ) / 100;
}

int ReachabilityLeaseTable::stretchPercentFor( const HeardAnnounce& heard, const AnnounceConfig& config )
{
  const bool is_wired = heard.interfaceClass == PeerLink::Class::Ethernet || heard.interfaceClass == PeerLink::Class::Loopback;
  return is_wired ? 100 : config.leaseWirelessStretchPercent;
}

bool ReachabilityLeaseTable::hasPair( const QUuid& uuid, const QByteArray& signing_key ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() && std::ranges::find( entry->pairs, signing_key, &Pair::signingKey ) != entry->pairs.cend();
}

bool ReachabilityLeaseTable::noteBye( const QUuid& uuid, const QByteArray& signing_key, quint64 counter )
{
  const auto entry = m_entries.find( uuid );
  if( entry == m_entries.end() )
    return false;

  const auto pair = std::ranges::find( entry->pairs, signing_key, &Pair::signingKey );
  if( pair == entry->pairs.end() || counter <= pair->lastCounter )
    return false;

  const bool had_claims = entry->hasClaims();
  // Kept: the Announce the Bye followed cannot be replayed to revive the claim.
  pair->lastCounter = counter;
  pair->broadcastClaim.reset();
  return settle( uuid, had_claims );
}

bool ReachabilityLeaseTable::setLinks( const QUuid& uuid, const QList<LeaseClaim>& connection_claims )
{
  if( connection_claims.isEmpty() && !m_entries.contains( uuid ) )
    return false;

  Entry& entry = m_entries[ uuid ];
  const bool had_claims = entry.hasClaims();
  entry.isKnown = true; // a link resolves to a user row
  entry.connectionClaims = connection_claims;
  return settle( uuid, had_claims );
}

bool ReachabilityLeaseTable::noteNearby( const QUuid& uuid, const QByteArray& beacon_key, int rssi, qint64 expires_at_msecs )
{
  Entry& entry = m_entries[ uuid ];
  entry.isKnown = true;
  const bool is_new = !entry.nearbyClaim.has_value();
  LeaseClaim claim;
  claim.source = LeaseClaim::Source::Nearby;
  claim.expiresAtMsecs = expires_at_msecs;
  claim.beaconKey = beacon_key;
  claim.rssi = rssi;
  entry.nearbyClaim = claim;
  return is_new;
}

bool ReachabilityLeaseTable::endNearby( const QUuid& uuid, bool* gone )
{
  if( gone != nullptr )
    *gone = false;
  const auto entry = m_entries.find( uuid );
  if( entry == m_entries.end() || !entry->nearbyClaim.has_value() )
    return false;

  entry->nearbyClaim.reset();
  const bool lost_last_claim = settle( uuid, true );
  if( gone != nullptr )
    *gone = lost_last_claim;
  return true;
}

bool ReachabilityLeaseTable::noteMesh( const QUuid& uuid, int hops, qint64 expires_at_msecs )
{
  Entry& entry = m_entries[ uuid ];
  entry.isKnown = true;
  const bool is_new = !entry.meshClaim.has_value();
  LeaseClaim claim;
  claim.source = LeaseClaim::Source::Mesh;
  claim.expiresAtMsecs = expires_at_msecs;
  claim.meshHops = hops;
  entry.meshClaim = claim;
  return is_new;
}

bool ReachabilityLeaseTable::endMesh( const QUuid& uuid, bool* gone )
{
  if( gone != nullptr )
    *gone = false;
  const auto entry = m_entries.find( uuid );
  if( entry == m_entries.end() || !entry->meshClaim.has_value() )
    return false;

  entry->meshClaim.reset();
  const bool lost_last_claim = settle( uuid, true );
  if( gone != nullptr )
    *gone = lost_last_claim;
  return true;
}

void ReachabilityLeaseTable::forget( const QUuid& uuid )
{
  m_entries.remove( uuid );
}

ReachabilityLeaseTable::Dropped ReachabilityLeaseTable::voidAddress( const NetworkAddress& address )
{
  return dropBroadcastClaims( [ &address ]( const QUuid&, const LeaseClaim& claim ) { return claim.address == address; } );
}

ReachabilityLeaseTable::Dropped ReachabilityLeaseTable::keepInterfaces( const QSet<int>& live_interface_indexes )
{
  // Index 0: the OS did not say which interface -- nothing tells it is gone.
  return dropBroadcastClaims( [ &live_interface_indexes ]( const QUuid&, const LeaseClaim& claim )
  {
    return claim.interfaceIndex != 0 && !live_interface_indexes.contains( claim.interfaceIndex );
  } );
}

ReachabilityLeaseTable::Dropped ReachabilityLeaseTable::expire( qint64 now_msecs )
{
  Dropped dropped = dropBroadcastClaims( [ now_msecs ]( const QUuid&, const LeaseClaim& claim ) { return claim.expiresAtMsecs <= now_msecs; } );

  // Collected first, settled after, as dropBroadcastClaims() does.
  for( auto entry = m_entries.begin(); entry != m_entries.end(); ++entry )
  {
    if( entry->nearbyClaim.has_value() && entry->nearbyClaim->expiresAtMsecs <= now_msecs )
      dropped.nearbyLost.append( entry.key() );
    if( entry->meshClaim.has_value() && entry->meshClaim->expiresAtMsecs <= now_msecs )
      dropped.meshLost.append( entry.key() );
  }
  for( const QUuid& uuid : std::as_const( dropped.nearbyLost ) )
    m_entries[ uuid ].nearbyClaim.reset();
  for( const QUuid& uuid : std::as_const( dropped.meshLost ) )
    m_entries[ uuid ].meshClaim.reset();
  for( const QList<QUuid>* lost : { &dropped.nearbyLost, &dropped.meshLost } )
  {
    for( const QUuid& uuid : *lost )
    {
      if( settle( uuid, true ) && !dropped.gone.contains( uuid ) )
        dropped.gone.append( uuid );
    }
  }
  return dropped;
}

ReachabilityLeaseTable::Dropped ReachabilityLeaseTable::endBroadcastClaimsOf( const QSet<QUuid>& uuids )
{
  return dropBroadcastClaims( [ &uuids ]( const QUuid& uuid, const LeaseClaim& ) { return uuids.contains( uuid ); } );
}

QList<LeaseClaim> ReachabilityLeaseTable::claims( const QUuid& uuid ) const
{
  QList<LeaseClaim> all;
  const auto entry = m_entries.constFind( uuid );
  if( entry == m_entries.cend() )
    return all;

  for( const Pair& pair : entry->pairs )
  {
    if( pair.broadcastClaim.has_value() )
      all.append( *pair.broadcastClaim );
  }
  if( entry->nearbyClaim.has_value() )
    all.append( *entry->nearbyClaim );
  if( entry->meshClaim.has_value() )
    all.append( *entry->meshClaim );
  all.append( entry->connectionClaims );
  return all;
}

bool ReachabilityLeaseTable::hasBroadcastClaim( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() && std::ranges::any_of( entry->pairs, []( const Pair& pair ) { return pair.broadcastClaim.has_value(); } );
}

bool ReachabilityLeaseTable::hasNearbyClaim( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() && entry->nearbyClaim.has_value();
}

bool ReachabilityLeaseTable::hasMeshClaim( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() && entry->meshClaim.has_value();
}

bool ReachabilityLeaseTable::hasBroadcastClaimUnder( const QUuid& uuid, const QByteArray& signing_key ) const
{
  const auto entry = m_entries.constFind( uuid );
  if( entry == m_entries.cend() )
    return false;
  const auto pair = std::ranges::find( entry->pairs, signing_key, &Pair::signingKey );
  return pair != entry->pairs.cend() && pair->broadcastClaim.has_value();
}

std::optional<LeaseClaim> ReachabilityLeaseTable::broadcastClaimUnder( const QUuid& uuid, const QByteArray& signing_key ) const
{
  const auto entry = m_entries.constFind( uuid );
  if( entry == m_entries.cend() )
    return std::nullopt;
  const auto pair = std::ranges::find( entry->pairs, signing_key, &Pair::signingKey );
  return pair != entry->pairs.cend() ? pair->broadcastClaim : std::nullopt;
}

QList<QUuid> ReachabilityLeaseTable::uuidsHeardAt( const NetworkAddress& address ) const
{
  QList<QUuid> heard_there;
  for( auto entry = m_entries.cbegin(); entry != m_entries.cend(); ++entry )
  {
    const bool is_there = std::ranges::any_of( entry->pairs, [ &address ]( const Pair& pair )
    {
      return pair.broadcastClaim.has_value() && pair.broadcastClaim->address == address;
    } );
    if( is_there )
      heard_there.append( entry.key() );
  }
  return heard_there;
}

quint64 ReachabilityLeaseTable::lastCounter( const QUuid& uuid ) const
{
  quint64 highest = 0;
  const auto entry = m_entries.constFind( uuid );
  if( entry != m_entries.cend() )
  {
    for( const Pair& pair : entry->pairs )
      highest = std::max( highest, pair.lastCounter );
  }
  return highest;
}

bool ReachabilityLeaseTable::hasAnnouncedVersions( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() && entry->hasVersions;
}

QDateTime ReachabilityLeaseTable::announcedProfileVersion( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() ? entry->profileVersion : QDateTime();
}

QDateTime ReachabilityLeaseTable::announcedAvatarVersion( const QUuid& uuid ) const
{
  const auto entry = m_entries.constFind( uuid );
  return entry != m_entries.cend() ? entry->avatarVersion : QDateTime();
}

QList<QUuid> ReachabilityLeaseTable::uuids() const
{
  return m_entries.keys();
}

bool ReachabilityLeaseTable::settle( const QUuid& uuid, bool had_claims )
{
  const auto entry = m_entries.find( uuid );
  if( entry == m_entries.end() )
    return had_claims;

  const bool has_claims = entry->hasClaims();
  if( !has_claims && !entry->isKnown )
    m_entries.erase( entry ); // an unknown uuid keeps nothing beyond its claims
  return had_claims && !has_claims;
}
