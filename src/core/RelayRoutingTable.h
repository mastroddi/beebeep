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

#ifndef MM_RELAYROUTINGTABLE_H
#define MM_RELAYROUTINGTABLE_H

#include "CoreTypes.h"
#include "GossipHintTable.h"
#include "NetworkAddress.h"

#include <QHash>
#include <QList>
#include <QUuid>

#include <functional>

/**
 * @class RelayRoutingTable
 * @brief Per-node relay state: the candidate hops toward each user this node can't reach directly, and the address each was last seen at.
 *
 * Learned from GossipPayload: for every userId reported by a directly
 * connected peer, that peer becomes a **candidate** hop. A
 * distance-vector-style local table, never transmitted as a whole (a
 * source-routed path was rejected).
 *
 * **Keyed by the destination's uuid, whether or not it has a user row**:
 * gossip's word makes no row, and a person gets one only when something
 * proves them. Their routes are already here under the same key by then, so
 * nothing moves. A hop stays a VNumber: it is a peer we hold a link to.
 * Who has no row yet is the hints() table's, and a hint lives exactly as
 * long as a route to it.
 *
 * **Several candidates per user, ranked, never overwritten**: each keeps
 * how many deliveries through it failed in a row and when one last
 * succeeded (both reported by Core from DeliveryAcks and ack timeouts).
 * candidatesFor() ranks fewest consecutive failures first, then most
 * recent success, then hops that relay for everyone before hops that
 * relay only for their contacts (health evidence outranks the announced
 * mode, since a contacts-only hop that already worked for us clearly
 * accepts us), then most recent announcement. **Failures only
 * demote a candidate, never remove it**: gossip is still sent once per
 * connection, so a removed candidate would never come back -- a hop that
 * fails only because the final recipient is away for a while would
 * otherwise be lost for good. A candidate is removed only when the hop
 * itself withdraws the route (removeCandidate()) or this node loses its own
 * link to the hop (removeCandidatesVia()) -- both safe because every new
 * direct link is announced again by both sides.
 *
 * **The address each user was last seen at** -- what gossip reported, or
 * the peer's own address on its last direct connection -- and nothing
 * more: the dial toward it -- when, how often, after which failures -- is
 * SmartDialer's alone (one owner for every dial's backoff). Core reads
 * the address back to ask for an on-demand dial when a message is queued
 * for a user it cannot reach directly.
 *
 * **Deliberately in-memory only, never persisted across restarts**: a
 * restart has zero live connections until discovery/gossip runs again, so
 * persisting a stale route would be pure overhead. Ordering uses a
 * monotonic counter, not wall-clock time, so ranking is deterministic.
 */
class RelayRoutingTable
{
public:
  /**
   * @brief Constructs an empty table.
   */
  RelayRoutingTable();

  RelayRoutingTable( const RelayRoutingTable& ) = delete;
  RelayRoutingTable& operator=( const RelayRoutingTable& ) = delete;
  RelayRoutingTable( RelayRoutingTable&& ) = delete;
  RelayRoutingTable& operator=( RelayRoutingTable&& ) = delete;

  /**
   * @brief Records hop_user_id as a candidate toward user_uuid, or refreshes it if already known.
   *
   * A refresh counts as the most recent announcement and clears the
   * candidate's consecutive failures -- the hop just reported a live link
   * to that user again, which is fresher evidence than older failures.
   */
  void addCandidate( const QUuid& user_uuid, VNumber hop_user_id );

  /**
   * @brief Every candidate hop toward user_uuid, best first (see this class's own comment for the ranking).
   * @param user_uuid The user to reach.
   * @param is_contacts_only_hop Tells whether a hop relays only for its contacts; such hops rank after equally healthy others. Empty: no hop is.
   * @return Empty if none is known. Whether each hop is usable right now (online, not blocked, relaying at all) is the caller's decision.
   */
  [[nodiscard]] QList<VNumber> candidatesFor( const QUuid& user_uuid, const std::function<bool( VNumber )>& is_contacts_only_hop = {} ) const;

  /** For each hop that took over a hint's charge when another route went, the uuids it now answers for. */
  using Recharges = QHash<VNumber, QList<QUuid>>;

  /**
   * @brief Forgets hop_user_id as a candidate toward user_uuid -- that hop withdrew the route. No-op if unknown.
   * @return The hints whose charge moved to a hop that remains; a hint with no route left is forgotten.
   */
  Recharges removeCandidate( const QUuid& user_uuid, VNumber hop_user_id );

  /**
   * @brief Forgets hop_user_id as a candidate toward every user -- this node lost its own link to that hop.
   * @return As removeCandidate().
   */
  Recharges removeCandidatesVia( VNumber hop_user_id );

  /** @brief Forgets user_uuid altogether: its candidates, its address and its hint -- its row is being erased. */
  void forgetUser( const QUuid& user_uuid );

  /**
   * @brief Every user hop_user_id is currently a candidate toward -- the read-only inverse of removeCandidatesVia().
   *
   * What a receiver expects a peer's own gossip list to name beyond what
   * it reaches itself, and what an authoritative full list from that peer
   * is checked against: a user listed here and absent from that list no
   * longer has this hop as a route.
   * @param hop_user_id The hop to look through.
   * @return In no particular order; empty if that hop is a candidate toward nobody.
   */
  [[nodiscard]] QList<QUuid> usersReachableVia( VNumber hop_user_id ) const;

  /** @brief Every user some hop is a candidate toward, in no particular order -- the routes a digest's widened expectation counts (Core::peerListDigestIsAcceptable()). */
  [[nodiscard]] QList<QUuid> routedUsers() const;

  /** @brief True if at least one candidate hop toward user_uuid is known. */
  [[nodiscard]] bool hasCandidates( const QUuid& user_uuid ) const;

  /** @brief A message to user_uuid sent through hop_user_id was acknowledged: clears its failures and makes it the most recent success. No-op for an unknown candidate. */
  void recordDeliverySucceeded( const QUuid& user_uuid, VNumber hop_user_id );

  /** @brief A message to user_uuid sent through hop_user_id went unacknowledged: one more consecutive failure. No-op for an unknown candidate. */
  void recordDeliveryFailed( const QUuid& user_uuid, VNumber hop_user_id );

  /** @brief user_uuid was last seen at address -- reported by gossip, or its own address on a direct connection: remembered, replacing an earlier one (the peer may have moved, e.g. onto a VPN). */
  void noteLastAddress( const QUuid& user_uuid, const NetworkAddress& address );

  /** @brief The address user_uuid was last seen at (noteLastAddress()); a default-constructed one if none. */
  [[nodiscard]] NetworkAddress lastAddress( const QUuid& user_uuid ) const;

  /** @brief The people named by gossip and holding no row, read-only: everything that changes one goes through this class, which keeps it in step with the routes. */
  [[nodiscard]] const GossipHintTable& hints() const noexcept;

  /** @brief reporter_id named user_uuid, which has no row: see GossipHintTable::note(). */
  GossipHintTable::KeyReport noteHint( const QUuid& user_uuid, VNumber reporter_id, const QByteArray& e2e_key );

  /** @brief The reporter of user_uuid's hint key is gone for good: see GossipHintTable::disownKey(). */
  void disownHintKey( const QUuid& user_uuid );

  /**
   * @brief user_uuid has a row now: it stops being a hint, and its routes and address stay.
   * @return The key the hint held, to be pinned on the row; empty if none, or it was no hint.
   */
  QByteArray takeHintKey( const QUuid& user_uuid );

  /**
   * @brief Forgets hints past max_hints (GossipHintTable::evictOver()), with their routes and addresses.
   * @return How many went.
   */
  int evictHintsOver( int max_hints );

private:
  struct Candidate
  {
    VNumber hopUserId = ID_INVALID;
    quint64 announcedOrder = 0;
    quint64 lastSuccessOrder = 0; // 0 == never succeeded
    int consecutiveFailures = 0;
  };

  [[nodiscard]] Candidate* findCandidate( const QUuid& user_uuid, VNumber hop_user_id );

  /** @brief hop_user_id's candidate toward user_uuid has just gone: a hint with no route left goes too, one charged to that hop moves to one that remains, recorded in recharges. */
  void afterCandidateRemoved( const QUuid& user_uuid, VNumber hop_user_id, Recharges& recharges );

  QHash<QUuid, QList<Candidate>> m_candidates;
  QHash<QUuid, NetworkAddress> m_lastAddresses;
  GossipHintTable m_hints;
  quint64 m_order = 0;
};

#endif // MM_RELAYROUTINGTABLE_H
