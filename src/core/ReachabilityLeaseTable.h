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

#ifndef MM_REACHABILITYLEASETABLE_H
#define MM_REACHABILITYLEASETABLE_H

#include "AnnounceConfig.h"
#include "HeardAnnounce.h"
#include "LeaseClaim.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QSet>
#include <QUuid>

#include <optional>

/**
 * @class ReachabilityLeaseTable
 * @brief Core's claims that a peer is reachable, per uuid, each with its source and expiry.
 *
 * Fed by what the network thread accepted (NetworkManager::announceHeard(),
 * byeHeard(), addressClaimVoided()) and by the links Core already tracks. A
 * plain container with mechanical rules, no choice in it -- so not a Smart
 * class: whose an Announce is, is Core's knowledge, taken before anything
 * reaches here (the binding a link told: an anonymous Announce names
 * nobody).
 *
 * **Decides nothing the user sees**: a connection still means online. A
 * uuid losing its last claim is reported to the caller, which signals it
 * (Core::leaseExpired()) and never touches User::Status.
 *
 * **A Nearby claim outlives the link beside it**: a contact recognised over
 * Bluetooth keeps it until its expiry, so a traffic link closing while their
 * advertisements are still heard leaves them nearby, never without a claim
 * in between -- Online, then Nearby, then nothing at the claim's expiry.
 *
 * **Per Announce id inside a uuid**: a peer announces under an id per
 * network and a new one each period, so a uuid holds one pair per id it was
 * heard under, each with its own counter and claim.
 *
 * **Bounded**: an entry for a uuid with no user row (is_known false) exists
 * only after the network thread's capped verify and is removed with its last
 * claim, at most AnnounceConfig::validityMaxSecs x the wireless stretch away
 * -- nothing beyond its claims is kept for it (no counter once its claims
 * are gone). An entry of a known user keeps its pairs' counters for the
 * session: at most one per user row (forget() when the row goes), and inside
 * it a pair whose claim ended is pruned, all but one.
 * Now is always an argument (Core's monotonic clock), never read here.
 */
class ReachabilityLeaseTable
{
public:
  /** @brief What noteAnnounce() made of an Announce. */
  enum class Noted
  {
    Accepted, /**< A Broadcast claim added or renewed. */
    Stale     /**< Its counter was not above the last one accepted from that pair: a repeat or a replay, ignored. */
  };

  /**
   * @struct Dropped
   * @brief What a drop of Broadcast claims (expire(), voidAddress(), keepInterfaces()) did.
   *
   * **Two lists, not one**: a uuid that lost a Broadcast claim may still
   * be heard under another id, or still linked -- Core decides what
   * "heard" means (Core::refreshHeardInBroadcast()), so it is told every
   * uuid touched.
   */
  struct Dropped
  {
    QList<QUuid> touched; /**< Lost at least one Broadcast claim, of whichever pair. */
    QList<QUuid> gone;    /**< Had a claim of any kind and has none now: leaseExpired(). */
    QList<QUuid> nearbyLost; /**< Lost its Nearby claim (expire() only). */
    QList<QUuid> meshLost;   /**< Lost its Mesh claim (expire() only). */
  };

  ReachabilityLeaseTable() = default;

  /**
   * @brief Records an Announce of an id a link bound to uuid (Core's binding table).
   *
   * The claim expires at now + clamp( T, [validityMinSecs, validityMaxSecs] )
   * -- our bounds, never the sender's -- stretched by
   * wirelessStretchPercent when the interface it arrived on is not wired
   * (anything but Ethernet or Loopback, an unknown one included).
   *
   * @param uuid Whose the Announce's id is.
   * @param heard The Announce the network thread accepted, with its source address and the interface it arrived on.
   * @param is_known The uuid has a user row: the entry outlives its claims.
   * @param config The [Scaling] bounds: validityMinSecs, validityMaxSecs, wirelessStretchPercent.
   * @param now_msecs Monotonic milliseconds.
   * @return Accepted, or Stale for a repeat or a replay.
   */
  Noted noteAnnounce( const QUuid& uuid, const HeardAnnounce& heard, bool is_known, const AnnounceConfig& config, qint64 now_msecs );

  /**
   * @brief Records an Announce Core judged out of sight (CircleSight): no claim, and the claim its pair held ends now.
   *
   * **As its Bye would, for the lease**: the counter is kept as a Bye's
   * is, so the Announce before it cannot be replayed here to bring the
   * claim back, while a newer one in sight brings it back at once. Nothing
   * is added for a pair not in the table -- an installation out of sight
   * costs no entry.
   *
   * @param uuid Whose the Announce's id is.
   * @param id The Announce's id.
   * @param counter Its counter.
   * @param gone Optional: set true when its uuid had a claim before and has none now.
   * @return Stale for a repeat or a replay of that id, Accepted otherwise.
   */
  Noted noteOutOfSight( const QUuid& uuid, const QByteArray& id, quint64 counter, bool* gone = nullptr );

  /**
   * @brief When a Broadcast claim heard now from heard expires: now + clamp( T, [validityMinSecs, validityMaxSecs] ), stretched off a wire.
   *
   * What noteAnnounce() gives a claim, and how long whatever else an
   * Announce told is worth keeping (CirclesHeard).
   */
  [[nodiscard]] static qint64 broadcastExpiryMsecs( const HeardAnnounce& heard, const AnnounceConfig& config, qint64 now_msecs );

  /** @brief What a claim heard from heard is stretched by, in percent: 100 on a wire (Ethernet, loopback), leaseWirelessStretchPercent on anything else, an interface whose kind cannot be told included. */
  [[nodiscard]] static int stretchPercentFor( const HeardAnnounce& heard, const AnnounceConfig& config );


  /**
   * @brief Records a Bye of an id bound to uuid: that id's Broadcast claim expires now.
   * @return True when uuid had a claim before and has none now.
   */
  bool noteBye( const QUuid& uuid, const QByteArray& id, quint64 counter );

  /**
   * @brief uuid's live links now, as Core's PeerLinkTable holds them: its Connection claims become exactly these.
   *
   * **Synced from the link table, never kept apart from it**: Core calls it
   * on every link up and down and on a disconnection, which also covers a
   * missed linkDown() the way PeerLinkTable::removeLinks() does.
   * @return True when uuid had a claim before and has none now.
   */
  bool setLinks( const QUuid& uuid, const QList<LeaseClaim>& connection_claims );

  /**
   * @brief A contact recognised one Bluetooth hop away was heard: their Nearby claim added or renewed.
   *
   * **Only for a user row**: a beacon id is recognised only as a contact's
   * (BluetoothRecognition), so the entry is a known one.
   * @param uuid The contact.
   * @param beacon_key The beacon id it was heard by, or a device key (BluetoothBeaconMap::keyOf()).
   * @param rssi The signal, dBm.
   * @param expires_at_msecs The sighting + bluetoothNearbyLeaseSecs, monotonic.
   * @return True when uuid had no Nearby claim before: nearbyHeard().
   */
  bool noteNearby( const QUuid& uuid, const QByteArray& beacon_key, int rssi, qint64 expires_at_msecs );

  /**
   * @brief Ends uuid's Nearby claim now -- the contact was blocked or their key changed.
   * @param uuid The contact; one with no claim is not an error.
   * @param gone Optional: set true when uuid had a claim before and has none now.
   * @return True when uuid had a Nearby claim.
   */
  bool endNearby( const QUuid& uuid, bool* gone = nullptr );

  /**
   * @brief A contact's presence came over the Bluetooth mesh: their Mesh claim added or renewed.
   *
   * **Only for a user row**: a flooded presence opens only for a contact
   * (CompactInbox), so the entry is a known one.
   * @param uuid The contact.
   * @param hops How many hops the presence came over, 1 for a neighbour.
   * @param expires_at_msecs When the presence's validity ends, monotonic.
   * @return True when uuid had no Mesh claim before: meshHeard().
   */
  bool noteMesh( const QUuid& uuid, int hops, qint64 expires_at_msecs );

  /**
   * @brief Ends uuid's Mesh claim now -- the contact was blocked or their key changed.
   * @param uuid The contact; one with no claim is not an error.
   * @param gone Optional: set true when uuid had a claim before and has none now.
   * @return True when uuid had a Mesh claim.
   */
  bool endMesh( const QUuid& uuid, bool* gone = nullptr );

  /** @brief Every uuid with a Nearby or a Mesh claim now. */
  [[nodiscard]] QList<QUuid> heardOverBluetooth() const;

  /** @brief Forgets uuid entirely -- its user row was removed. */
  void forget( const QUuid& uuid );

  /**
   * @brief Nobody is at address any more (connectionEndFindsNobody()): every Broadcast claim there is void, until the next accepted Announce.
   * @return The uuids no longer heard in broadcast, and those left with no claim at all.
   */
  [[nodiscard]] Dropped voidAddress( const NetworkAddress& address );

  /**
   * @brief Our interfaces now: every Broadcast claim learned through one not in live_interface_indexes is dropped.
   * @return The uuids no longer heard in broadcast, and those left with no claim at all.
   */
  [[nodiscard]] Dropped keepInterfaces( const QSet<int>& live_interface_indexes );

  /**
   * @brief Our circles changed and uuids are out of their sight now: every Broadcast claim of theirs ends, as at their Bye.
   *
   * **The counters are kept**, as noteOutOfSight() keeps them: an Announce
   * already accepted cannot bring the claim back, while a newer one in
   * sight does at once.
   * @return The uuids no longer heard in broadcast, and those left with no claim at all.
   */
  [[nodiscard]] Dropped endBroadcastClaimsOf( const QSet<QUuid>& uuids );

  /**
   * @brief Drops every Broadcast, Nearby and Mesh claim whose expiry has passed -- called on Core's tick, no timer per peer.
   * @return The uuids no longer heard in broadcast, those no longer nearby or over the mesh, and those left with no claim at all.
   */
  [[nodiscard]] Dropped expire( qint64 now_msecs );

  /** @brief Every claim of uuid, Broadcast, Nearby, Mesh, then Connection; empty for a uuid with none. */
  [[nodiscard]] QList<LeaseClaim> claims( const QUuid& uuid ) const;

  /** @brief Whether uuid has a live Broadcast claim -- heard first-hand, not only connected. */
  [[nodiscard]] bool hasBroadcastClaim( const QUuid& uuid ) const;

  /** @brief Whether uuid has a live Nearby claim -- recognised one Bluetooth hop away. */
  [[nodiscard]] bool hasNearbyClaim( const QUuid& uuid ) const;

  /** @brief Whether uuid has a live Mesh claim -- their presence came over the Bluetooth mesh. */
  [[nodiscard]] bool hasMeshClaim( const QUuid& uuid ) const;

  /** @brief uuid's live Broadcast claim that lasts longest, of whichever of its ids -- where and on which of our interfaces it was heard last. */
  [[nodiscard]] std::optional<LeaseClaim> latestBroadcastClaim( const QUuid& uuid ) const;
  /** @brief Every uuid with a live Broadcast claim at address, of whichever pair -- whom an attempt there was for. */
  [[nodiscard]] QList<QUuid> uuidsHeardAt( const NetworkAddress& address ) const;

  /** @brief Every uuid remembered, with claims or not. */
  [[nodiscard]] QList<QUuid> uuids() const;

private:
  /**
   * @struct Pair
   * @brief What was heard under one Announce id of the uuid.
   */
  struct Pair
  {
    QByteArray id;
    quint64 lastCounter{ 0 };
    std::optional<LeaseClaim> broadcastClaim; /**< Where its last accepted Announce was heard; one only -- see noteAnnounce(). */
  };

  /**
   * @struct Entry
   * @brief One uuid.
   */
  struct Entry
  {
    QList<Pair> pairs;
    QList<LeaseClaim> connectionClaims;
    std::optional<LeaseClaim> nearbyClaim;
    std::optional<LeaseClaim> meshClaim;
    bool isKnown{ false };

    [[nodiscard]] bool hasClaims() const noexcept;
  };

  /** @brief Removes the entry when it keeps nothing worth keeping (unknown, no claims); true when uuid lost its last claim. */
  bool settle( const QUuid& uuid, bool had_claims );

  /** @brief Drops the Broadcast claims for which drop( uuid, claim ) is true from every pair -- see Dropped. */
  template <typename Predicate>
  [[nodiscard]] Dropped dropBroadcastClaims( Predicate drop );

  QHash<QUuid, Entry> m_entries; /**< Bounded as the class comment says. */
};

#endif // MM_REACHABILITYLEASETABLE_H
