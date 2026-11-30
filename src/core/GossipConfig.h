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

#ifndef MM_GOSSIPCONFIG_H
#define MM_GOSSIPCONFIG_H

#include <QtGlobal>

/**
 * @struct GossipConfig
 * @brief Every tunable number behind the peer-list digest, in one place.
 *
 * **Not one literal among them, by decision**: every figure was a
 * hypothesis, to be set against measurements on real networks. So each is
 * a named parameter, settable from `beebeep.rc`'s `[Scaling]` section,
 * from a repeatable `--param=<name>=<value>`, and from the console's
 * `set_parameter` while a mesh of two hundred is running -- and reported
 * back by `network_stats`, so a measurement's CSV says under which numbers
 * it was taken. GossipConfigStore owns the names, the defaults' validation
 * and all three of those paths.
 *
 * **A plain value held by Core, not a snapshot store**: unlike
 * ConnectionSocketConfig, whose ConnectionSocketConfigStore exists because
 * a ConnectionSocket is built on the network thread, every reader and
 * every writer of these numbers is on Core's own thread (the console's
 * setter arrives through ConsoleServer's runOnCoreThread()). A mutex would
 * guard nothing. Injectable in tests through Core::setGossipConfig().
 *
 * **Deliberately bare camelCase fields**: a plain data holder, like
 * ConnectionSocketConfig, with no invariant of its own to protect -- what
 * makes a set of values coherent is GossipConfigStore's validation, not
 * this struct.
 */
struct GossipConfig
{
  int digestIntervalTicks{ 300 };          /**< Ticks between two PeerListDigest messages to the same peer, connect time counting as the first; ~5 minutes at TickManager's default 1 s cadence. */
  int maxDigestsPerTick{ 4 };              /**< At most this many peers are sent their periodic digest in the same tick, so a large LAN spreads over several ticks instead of one burst. Twice the 2 of the full list it replaces, a digest being a hundredth of the size. */
  qint64 quietMsecs{ 2000 };               /**< How long this node's own set of directly reachable peers must have been unchanged before a disagreeing digest is acted on: a join or a leave still in flight has arrived by then, which is what makes a newcomer's first minute free. */
  qint64 maxMismatchWaitMsecs{ 30000 };    /**< Longest a disagreeing digest waits for that quiet, however busy the network stays. */
  int maxRequestsPerTick{ 4 };             /**< At most this many PeerListRequest messages leave in the same tick, whatever came due. */
  qint64 minMsecsBetweenRequests{ 30000 }; /**< Shortest interval between two PeerListRequest messages to the same peer. */
  qint64 minMsecsBetweenListAnswers{ 10000 }; /**< Shortest interval between two full peer lists sent in answer to the same peer's requests -- what a peer asking in a loop costs us. */
  int bootstrapRequests{ 2 };              /**< How many of the first peers to connect after this node had none at all are asked for the full list straight away -- see Core::sendBootstrapPeerListRequestTo(). Two, because the very first peer may itself be a newcomer with nothing to tell; 0 switches the bootstrap off. */
  qint64 unreachedHeardGraceMsecs{ 5000 }; /**< How long a peer heard first-hand but reached by no link and no route waits for our dialer to report the end of its attempt before one PeerListRequest asks for a route to it anyway -- SmartHeardUnreached's backstop, for a dial whose end is never reported. Past a dial's connect timeout, so a dial still getting there wins. A reported end does not wait for it. */
  int hintsMax{ 16384 };                   /**< How many people named by gossip and owning no user row this node remembers, at most: past it the reporter holding the most loses its oldest first. Four full lists of the largest size a list can have. */
  int cardRowsPerNeighbour{ 4096 };        /**< How many user rows one neighbour's identity cards may have made while their people stay unmet: past it, what that neighbour names stays without a row and its cards are no longer asked for. As many as one full list can name, so an honest relay in an airport is not cut. */
  int placeholderSweepActiveDays{ 30 };    /**< After how many of this installation's active days a row made from a card, never met, named by nothing and with no route is erased; 0 for never. */
  int relayReplayWindowEnvelopes{ 64 };    /**< How many sealed relay envelopes of one origin below the highest it accepted are still accepted once, for copies overtaking each other on two routes (RelayReplayWindow); clamped to 1..64, one bit each. An envelope older than the window, or taken, is refused as a replay. */
  // What one neighbour's link may make this node forward, whatever origins its envelopes name (Core::relayAdmissionRefusal()).
  int relayNeighbourEnvelopesPerTick{ 80 };        /**< Envelopes added back to a neighbour's bucket each tick: four origins' worth. */
  int relayNeighbourEnvelopeBurst{ 160 };          /**< Most envelopes a neighbour's bucket holds, what a new link starts with. */
  int relayNeighbourBytesPerTick{ 4 * 1024 * 1024 }; /**< Bytes added back to a neighbour's bucket each tick. */
  int relayNeighbourByteBurst{ 16 * 1024 * 1024 };   /**< Most bytes a neighbour's bucket holds. */
  // What one origin may make this node forward through one link, fairness among the origins a link carries (Core::relayAdmissionRefusal()).
  int relayOriginEnvelopesPerTick{ 20 };            /**< Envelopes added back to an origin's bucket each tick. */
  int relayOriginEnvelopeBurst{ 40 };               /**< Most envelopes an origin's bucket holds, what a new origin starts with. */
  int relayOriginBytesPerTick{ 1024 * 1024 };       /**< Bytes added back to an origin's bucket each tick. */
  int relayOriginByteBurst{ 4 * 1024 * 1024 };      /**< Most bytes an origin's bucket holds. */
  // What this node does with a RateLimited refusal of its own ChatMessage (Core::retrySoonAfterRateLimitedRefusal()).
  int relayRateLimitedRetriesInARow{ 3 };           /**< Early retries in a row per (message, recipient) through one hop before the normal ack retry is back; 0: no early retry. */
  int relayTrackedEnvelopesMax{ 1024 };             /**< Relay envelopes handed to a next hop remembered at once, so a refusal can be matched to one; the oldest is forgotten past it. Sized for a burst through one hop: 15 messages to a group of 60 split by one relay are about 450. */
  qint64 identityCardRequestMsecs{ 30000 }; /**< How long the identity cards asked of a peer whose gossip named people known here only by gossip wait for its answer: until then no other request asks for them, past it the next gossip naming them asks again -- see Core::requestIdentityCardsFrom(). */
};

#endif // MM_GOSSIPCONFIG_H
