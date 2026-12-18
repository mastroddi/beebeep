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

#ifndef MM_SMARTUNICASTANNOUNCE_H
#define MM_SMARTUNICASTANNOUNCE_H

#include "AnnounceConfig.h"
#include "KnownAddress.h"
#include "SearchDistance.h"

#include <QHostAddress>
#include <QList>
#include <QNetworkAddressEntry>
#include <QPair>
#include <QSet>

#include <array>
#include <functional>
#include <optional>

/**
 * @class SmartUnicastAnnounce
 * @brief Decides who gets our Announce by unicast on a first contact, in which order and at which pace.
 *
 * Where broadcast and multicast are filtered, nobody hears the start
 * burst; an Announce sent to a peer's address directly still arrives, and
 * the peer dials back (an accepted unicast Announce is treated as a
 * broadcast one). This class holds the **runs** of such Announces -- the
 * saved addresses of known peers, and later the own subnet and the subnet
 * lines -- and answers which targets are due now. It never sends.
 *
 * - **A round** begins with every "new here" Announce (a start, a
 *   restart, a search): within one round an address gets **one** unicast
 *   Announce, whatever list named it -- a run, a host line of the hosts
 *   file, a host dial (claim()).
 * - **One run per kind at a time**: a search while a run of that kind is
 *   still going adds nothing to it; the run is not restarted.
 * - **The order**: the saved addresses first (cheapest, likeliest), then
 *   the subnet lines, then the own subnet (a search only,
 *   ownSubnetTargets()); within a run, the order it was given. The saved rows themselves: the most recently reached
 *   first, at most `announceSavedAddressesMax` (savedRowsToAnnounce()).
 * - **The pace**: one token bucket shared by every run --
 *   `announceUnicastBurst` at once, then `announceUnicastPerSecond`. A
 *   target skipped costs no token: already sent in this round, or one the
 *   caller says is skipped (ours, blocked, or already linked).
 * - **A round nobody asked for opens late**: a start or a restart holds
 *   its runs a random 0..`announceUnicastStartJitterMsecs`, so a hundred
 *   computers switched on at eight with one hosts file do not sweep the
 *   same subnet in step; a person's search opens at once (beginRound()).
 *
 * **Monotonic time only, injected**, like SmartDialer: the pace is read
 * from the clock given to the constructor, so the tests drive it.
 */
class SmartUnicastAnnounce
{
public:
  /** @brief What a run announces to. In-process bookkeeping only, in the order the runs are served. */
  enum class Kind
  {
    SavedAddresses,
    SubnetLine,
    OwnSubnet,
    NumKinds
  };

  /**
   * @struct Due
   * @brief One target whose Announce leaves now.
   */
  struct Due
  {
    QHostAddress address; /**< Where the Announce goes, on our discovery port. */
    Kind kind;            /**< The run that named it, for the counters. */
  };

  /**
   * @struct SubnetLineCoverage
   * @brief What subnetLineTargets() made of one subnet line, for the log.
   */
  struct SubnetLineCoverage
  {
    qint64 networks{ 0 }; /**< The /24s of the line announced to (a line narrower than /24: 1). */
    qint64 leftOut{ 0 };  /**< Its /24s left out by the cap. */
  };

  /**
   * @struct SearchReach
   * @brief What a search at one distance would cover from where we are now, for the interface.
   */
  struct SearchReach
  {
    int addresses{ 0 };             /**< The targets of its own-subnet run (searchTargets()). */
    int seconds{ 0 };               /**< About how long the whole search takes, the listed networks with it (searchSeconds()). */
    bool beyondOwnNetwork{ false }; /**< Some of them lie outside every prefix we are on: the neighbouring networks. */
  };

  /**
   * @struct Progress
   * @brief How far all the runs going are, together: they share one pace, so only together they have an end.
   */
  struct Progress
  {
    int total{ 0 };        /**< The targets given since no run was going, those added meanwhile included. */
    int done{ 0 };         /**< Of them, the ones no longer waiting: announced to, or skipped. */
    int sent{ 0 };         /**< Of them, the ones really announced to. */
    qint64 msecsLeft{ 0 }; /**< How long the ones waiting take at the pace, the round's delay included. */
  };

  /** @brief Who opened a round: the delay before its runs is decided from it. */
  enum class RoundStart
  {
    Asked,    /**< A person's search: the runs go at once. */
    Automatic /**< A start, a restart: the runs wait a random delay. */
  };

  using MonotonicClock = std::function<qint64()>;
  using Random = std::function<quint32( quint32 bound )>; /**< A value in [0, bound). */
  using IsSkipped = std::function<bool( const QHostAddress& )>;

  /**
   * @brief A policy with no run and no round.
   * @param config The pace and the saved-addresses cap (`announceUnicast*`, `announceSavedAddressesMax`).
   * @param monotonic_msecs Milliseconds on a monotonic clock -- never the wall clock.
   * @param random The delay of an automatic round's runs is drawn from it; injected, so the tests decide it.
   */
  SmartUnicastAnnounce( const AnnounceConfig& config, MonotonicClock monotonic_msecs, Random random );

  SmartUnicastAnnounce( const SmartUnicastAnnounce& ) = delete;
  SmartUnicastAnnounce& operator=( const SmartUnicastAnnounce& ) = delete;
  SmartUnicastAnnounce( SmartUnicastAnnounce&& ) = delete;
  SmartUnicastAnnounce& operator=( SmartUnicastAnnounce&& ) = delete;

  /** @brief Takes new numbers; the tokens held are kept, capped at the new burst. */
  void setConfig( const AnnounceConfig& config );

  /**
   * @brief How many datagrams one target costs: 1, or 2 when the old `BEE-BEEP` rides beside each Announce (NetworkManager::announceRoundUnicast()).
   *
   * **The pace counts datagrams, not targets**: a run never sends more per
   * second than unicastPerSecond, whatever rides with it, so where BeeBEEP
   * 5.x is a fact a run takes twice as long instead of sending twice as
   * much. Doubled, a sweep of a mostly empty /24 at a high pace filled the
   * socket's send buffer with datagrams waiting on ARP, and the kernel
   * refused the rest, the one live peer's among them. Clamped to [1, the
   * burst], so a target is never unaffordable.
   */
  void setDatagramsPerTarget( int datagrams ) noexcept;

  // Rounds

  /**
   * @brief A "new here" Announce left: every address may get one unicast Announce again. Runs in progress go on.
   * @param start Asked opens the runs now; Automatic after a random delay up to `announceUnicastStartJitterMsecs` -- runs still waiting from an earlier round wait with it.
   */
  void beginRound( RoundStart start );

  /**
   * @brief A send outside the runs (a host line, a host dial): whether it may go, recorded as sent when it may.
   * @param address The target.
   * @return True the first time address is named in this round.
   */
  [[nodiscard]] bool claim( const QHostAddress& address );

  // Runs

  /**
   * @brief The saved rows a saved-addresses run announces to: the most recently reached first, one per address and per host name, at most the configured cap.
   * @param rows The rows Core passed (already filtered: known, not blocked).
   * @return The chosen rows, in the order to announce them.
   */
  [[nodiscard]] QList<KnownAddress> savedRowsToAnnounce( const QList<KnownAddress>& rows ) const;

  /**
   * @brief What savedRowsToAnnounce() keeps one row of: the host name, or the address when the row has no name.
   *
   * **Rows of one key share one fate**: a row left out behind another of
   * its key is announced to exactly when that one is.
   * @param row A saved row.
   * @return The key, case-folded and with an IPv4-mapped address folded.
   */
  [[nodiscard]] static QString savedRowKey( const KnownAddress& row );

  /**
   * @brief How many aligned /24s a search at distance announces to: `announceOwnSubnetRadius` at Near, `announceSearchMediumNetworks` at Medium, `announceSearchFarNetworks` at Far.
   *
   * Each step never fewer than the one before. **A radius of 0 is 0 at
   * every distance**: the administrator who turned the own-subnet run off
   * turned the wider ones off with it.
   */
  [[nodiscard]] static int searchBlocks( const AnnounceConfig& config, SearchDistance distance );

  /**
   * @brief The addresses an own-subnet run announces to, in order: outward from our address (+1, -1, +2...).
   *
   * **Our block first, then radius /24s in all**: a /25-/30 or a /24 is
   * every host address in it; a wider prefix (a /23, a /16) gives our /24;
   * then the nearest aligned /24s, inside the prefix -- or, with
   * cross_prefix, also outside it, **inside the private range that holds
   * our address** (10/8, 172.16/12, 192.168/16, 100.64/10), never a public
   * one: with a public address the prefix stays the bound. Every address
   * of them but the prefix's own network and broadcast addresses, and,
   * outside the prefix, each /24's .0 and .255. A /31, a /32 and IPv6 (a
   * /64 cannot be swept) give nothing.
   * **Deliberately radius 0 is no run at all**, whatever the prefix: an
   * ARP request to every address of the subnet can look like a scan to a
   * monitored network, and its administrator turns it off.
   * @param own_entries Our joined networks' address entries; only IPv4 ones count.
   * @param radius The /24s to cover (searchBlocks()).
   * @param cross_prefix True: the nearest /24s may lie outside our prefix (a search at Medium or Far, the administrator allowing it).
   * @return The targets, our own addresses excluded, each once.
   */
  [[nodiscard]] static QList<QHostAddress> ownSubnetTargets( const QList<QNetworkAddressEntry>& own_entries, int radius, bool cross_prefix = false );

  /**
   * @brief The addresses a search at distance announces to: ownSubnetTargets() over searchBlocks(), crossing our prefix only at Medium and Far and only when the administrator allows it.
   * @param own_entries Our joined networks' address entries.
   * @param config The block counts (`announceOwnSubnetRadius`, `announceSearchMediumNetworks`, `announceSearchFarNetworks`).
   * @param distance How far the search looks.
   * @param beyond_own_network The administrator's `[Network] SearchBeyondOwnNetwork`.
   */
  [[nodiscard]] static QList<QHostAddress> searchTargets( const QList<QNetworkAddressEntry>& own_entries, const AnnounceConfig& config,
                                                          SearchDistance distance, bool beyond_own_network );

  /**
   * @brief What a search at distance would cover, how long it would take, and whether it would leave our own network -- what the distance control shows.
   *
   * **Deliberately computed from the same targets the run takes**
   * (searchTargets()): a step the interface calls "about 2 minutes" or "the
   * networks next to yours" is exactly the run a press of Search starts.
   */
  [[nodiscard]] static SearchReach searchReach( const QList<QNetworkAddressEntry>& own_entries, const AnnounceConfig& config,
                                                SearchDistance distance, bool beyond_own_network,
                                                const QList<QPair<QHostAddress, int>>& listed_networks = QList<QPair<QHostAddress, int>>() );

  /**
   * @brief About how many seconds a search that asks addresses lasts: estimatedSeconds(), then the wait for the last answers, never under the shortest search.
   *
   * What the interface says before a search is what the search says as it begins.
   */
  [[nodiscard]] static int searchSeconds( int addresses, const AnnounceConfig& config ) noexcept;

  /**
   * @brief About how many seconds addresses unicast Announces take: the burst at once, the rest at `announceUnicastPerSecond`, rounded up.
   *
   * An estimate of a run alone: other runs share the same bucket.
   */
  [[nodiscard]] static int estimatedSeconds( int addresses, const AnnounceConfig& config ) noexcept;

  /** @brief Whether the whole IPv4 subnet lies inside one private range, the ones a search may cross into (10/8, 172.16/12, 192.168/16, 100.64/10). */
  [[nodiscard]] static bool isPrivateSubnet( const QHostAddress& network, int prefix_length );

  /**
   * @brief The addresses a subnet-lines run announces to: each line's in file order, ascending, at most max_networks /24s for all of them.
   *
   * **A line wider than /24 is split into its /24s**, the lowest first;
   * a narrower one counts as one. Every address of the line's subnet but
   * its own network and broadcast addresses. **Deliberately one cap over
   * all lines, not one per line**: what a start may cost is the whole
   * file's, however many lines it has.
   * @param subnets Each line's network address and prefix length (0-30), in file order.
   * @param max_networks `announceSubnetLinesMaxNetworks`; 0 announces to none.
   * @param coverage When given, filled with one entry per line, in the same order.
   * @return The targets, each once.
   */
  [[nodiscard]] static QList<QHostAddress> subnetLineTargets( const QList<QPair<QHostAddress, int>>& subnets, int max_networks,
                                                              QList<SubnetLineCoverage>* coverage = nullptr );

  /**
   * @brief Starts a run of kind over targets, in their order.
   * @param kind The run.
   * @param targets The addresses; duplicates are announced once.
   * @return False, and nothing changes, when a run of kind is still going.
   */
  bool startRun( Kind kind, const QList<QHostAddress>& targets );

  /** @brief Appends a target to the run of kind (a host name looked up late), starting the run if none is going. */
  void addToRun( Kind kind, const QHostAddress& target );

  /** @brief True while the run of kind has targets left. */
  [[nodiscard]] bool isRunning( Kind kind ) const noexcept;

  /** @brief Drops every run, the round and the answers: the network stopped. */
  void stop();

  // The pace

  /**
   * @brief The targets whose Announce leaves now, each recorded as sent in this round.
   * @param is_skipped True for a target never to announce to (ours, blocked, already linked); asked once per target reached in the queue.
   * @return The due targets, in order; at most the tokens held.
   */
  [[nodiscard]] QList<Due> takeDue( const IsSkipped& is_skipped );

  /** @brief How long until takeDue() would return something: 0 when now, nullopt when no run has targets left. */
  [[nodiscard]] std::optional<qint64> msecsUntilNextDue();

  /**
   * @brief How far the runs going are.
   *
   * **Counted again from the beginning only by a round that finds no run
   * going** (beginRound()): a run extended, or joined by another, goes on
   * from where it is with a larger total.
   */
  [[nodiscard]] Progress progress();

  /** @brief Drops the targets left of the run of kind: whoever asked stopped it. They are counted no more. */
  void dropRun( Kind kind );

  // Answers

  /**
   * @brief An Announce was accepted from address: whether it answers one of this round's runs.
   * @return True once per address and round, when a run sent to it.
   */
  [[nodiscard]] bool noteHeardFrom( const QHostAddress& address );

private:
  /** @brief Adds the tokens earned since the last refill. */
  void refill();

  AnnounceConfig m_config;
  MonotonicClock m_now;
  Random m_random;

  double m_tokens;
  int m_datagramsPerTarget{ 1 };
  qint64 m_lastRefillMsecs;
  qint64 m_roundOpensAtMsecs; /**< Before this, no run's target is due: the round's delay (beginRound()). */

  std::array<QList<QHostAddress>, static_cast<size_t>( Kind::NumKinds )> m_queues; /**< Each run's targets left, in order. */
  int m_total{ 0 }; /**< progress()'s total. */
  int m_sent{ 0 };  /**< progress()'s sent. */
  QSet<QHostAddress> m_sentThisRound;  /**< Every address announced to in this round, by a run or a claim(). */
  QSet<QHostAddress> m_sentByRuns;     /**< The subset a run sent to: the ones an answer is counted for. */
  QSet<QHostAddress> m_answered;       /**< The ones already counted as answering in this round. */
};

#endif // MM_SMARTUNICASTANNOUNCE_H
