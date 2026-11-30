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

#ifndef MM_DIALCONFIG_H
#define MM_DIALCONFIG_H

#include <QMetaType>

/**
 * @struct DialConfig
 * @brief Every tunable number of the dial discipline, in one place.
 *
 * The third family of scaling numbers after GossipConfig and
 * KeepaliveConfig, with the same four paths: DialConfigStore names them,
 * `beebeep.rc`'s `[Scaling]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 * Core holds them and hands them to the network thread
 * (Core::dialConfigChanged()), where SmartDialer reads them.
 *
 * **The connect timeout is not here**: it is a property of the socket,
 * snapshotted when the socket is built (KeepaliveConfig::connectTimeoutMsecs,
 * ConnectionSocketConfig) -- nothing SmartDialer decides with.
 *
 * **Every number keyed by an address is bounded** in entries and in age:
 * gossip is untrusted input and can name any number of addresses.
 *
 * **Deliberately bare camelCase fields**: a plain data holder with no
 * invariant of its own, like ConnectionSocketConfig.
 */
struct DialConfig
{
  // The budget
  int burst{ 100 };           /**< Tokens the bucket holds: dials that may start at once. What keeps a LAN of 100 as fast as without a budget. */
  int refillPerSecond{ 10 };  /**< Tokens added per second -- the brake on sustained dialing of addresses that never answer. */
  int maxInFlight{ 150 };     /**< Dials started and not yet settled, at most: the burst plus 50, a guard against handshakes that hang after the TCP connect. */

  // The queue
  int queueMaxEntries{ 1000 };         /**< Requests waiting for tokens, at most; beyond it the lowest-priority, oldest entry is dropped. */
  int queueEntryMaxAgeMsecs{ 60000 };  /**< A request still waiting this long after its turn first came is dropped (a retry ages from its due time, not from its failure): a discovery answer queued for minutes describes a LAN that no longer exists. */

  // Retries and backoff
  int busyRetryMinMsecs{ 1000 };         /**< A dial closed before any Hello (busy) is retried after a jittered delay from here... */
  int busyRetryMaxMsecs{ 5000 };         /**< ...to here, the window doubling at each consecutive busy until it merges into the backoff. */
  int backoffFirstMsecs{ 30000 };        /**< The first retry of a failed dial that is not discovery-driven; doubles, jittered, at each further failure. */
  int backoffCapMsecs{ 600000 };         /**< The longest backoff: an address reaching it becomes on-demand only. */
  int onDemandMinIntervalMsecs{ 30000 }; /**< Two on-demand dials toward one address are at least this far apart, however many messages ask; backoffCapMsecs apart once the address is on demand only. Manual never waits. */
  int addressStateMaxEntries{ 4096 };    /**< Addresses whose backoff/busy state is remembered, at most; beyond it the least recently used is forgotten. */
  int addressStateMaxAgeMsecs{ 3600000 }; /**< An address's backoff/busy state untouched for this long is forgotten. */

  // Per-prefix reachability memory
  int prefixFilteredAfterTimeouts{ 3 };     /**< Distinct hosts timing out in one prefix, with no success there, that mark it filtered (one dead host counts once). */
  int prefixFilteredProbeMsecs{ 1800000 };  /**< A filtered prefix still gets one proactive probe this often. */
  int prefixMemoryMaxEntries{ 1024 };       /**< Prefixes remembered, at most; beyond it the least recently used is forgotten. */
  int prefixMemoryMaxAgeMsecs{ 7200000 };   /**< A prefix untouched for this long is forgotten -- longer than the probe interval, so a filtered prefix is probed before it is forgotten. */

  // Discovery answer jitter
  int discoveryJitterAbovePeers{ 100 };           /**< No jitter on answering a discovery announcement up to this many online peers... */
  int discoveryJitterHandshakesPerSecond{ 20 };   /**< ...above it, a random delay in [0, (N - threshold) / this) seconds. */
  int discoveryJitterPeakWindowMsecs{ 60000 };

  // The dials an announcement of an identity not yet known may cause, node-wide (SmartNewcomerDials).
  int newcomerDialBurst{ 50 };          /**< Newcomer dials that may start at once: half of a hundred PCs switched on at nine, the rest within ten seconds. */
  int newcomerDialsPerSecond{ 5 };      /**< Newcomer dials added per second: a flood of fresh identities gets this many dials, not one per datagram. 0: only the burst. */
  int newcomerDialsInFlightMax{ 50 };   /**< Discovery dials started and not yet ended, at most, for a newcomer to be dialed. */    /**< N is the peak of online peers seen within this window, not the current count: after a switch reboot everybody is offline and everybody announces at once -- the very crowd the jitter is for. */
  int networkKeysRetryMsecs{ 30000 };    /**< The network not started for want of memory to derive the network password's keys (NetworkStartProblem::PasswordKeysMemory): the start is tried again after this long, until it starts, the password is turned off or the network stops. */
  int copyHeardDialsMax{ 4 };            /**< Distinct addresses a copy of this installation is dialed at, once each, per run (an Announce under our own signing key with a counter above ours; never our own loopback). Past it a copy heard is counted and never dialed, so a real copy's Announce replayed from addresses of someone's choosing dials nowhere new. 0: never. */

  // The saved addresses (KnownAddressRetention)
  int knownAddressNetworksPerUserMax{ 4 }; /**< Networks (an IPv4 /24, an IPv6 /64) whose last address of a peer is kept, at most: the most recent ones. A row the person typed does not count. */
  int knownAddressMaxAgeDays{ 30 };        /**< A saved address with no link for this many days is deleted, at each start and whenever a row is written. A row the person typed never expires. */
  int knownAddressDialWaitMsecs{ 2000 };   /**< At a start, the saved addresses get our Announce first; a row's dial leaves only this long after the last of those Announces left, and only when its peer has not linked meanwhile; a row no Announce can reach is dialed at once. 0: every row dialed at once. */

  // The bridge to BeeBEEP 5.x
  int legacyDiscoveryDialsInFlightMax{ 20 }; /**< Old-protocol dials a 5.x datagram or Bonjour record started and not yet through their handshake, at most: the ones past it wait (a bounded list) and leave as these end, never dropped -- an office of 5.x clients switched on together still links, at this many handshakes at once. */
  int legacyPasswordRefusedRedialMsecs{ 60000 }; /**< A saved 5.x address refused for the network password is dialed the old way again only on a new datagram from it, and at most once this often: each dial hands our password's token to a host that has just shown another one. A datagram inside the wait is dialed at its end. 0: at each datagram. */
};

Q_DECLARE_METATYPE( DialConfig )

#endif // MM_DIALCONFIG_H
