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

#ifndef MM_SMARTDIALER_H
#define MM_SMARTDIALER_H

#include "DialConfig.h"
#include "DialOutcome.h"
#include "DialReason.h"
#include "NetworkAddress.h"
#include "PrefixReachabilityMemory.h"

#include <QHash>
#include <QList>
#include <QUuid>

#include <functional>
#include <limits>
#include <optional>

/**
 * @class SmartDialer
 * @brief Decides when an outbound native dial may start: one global budget, a priority queue, and not-before times.
 *
 * The call sites say what kind of dial they have (DialReason) and
 * NetworkManager states the facts (is the address blocked, already
 * connected); whether the dial starts now, later, or never is decided
 * here -- the call sites only state facts.
 *
 * **The budget**: a token bucket -- dialBurst tokens, refilled at
 * dialRefillPerSecond -- and at most dialMaxInFlight dials started and
 * not yet settled. The burst is what keeps a LAN of 100 as fast as
 * without a budget; the refill is the brake on sustained dialing; the
 * in-flight cap guards against handshakes that hang. **Never scaled by
 * the effort level.**
 *
 * **A request that finds tokens dials at once**, from inside request()
 * itself -- not on the next tick, which would add up to a second to every
 * dial of a LAN of 100. Everything else waits in a queue ordered by
 * DialReason (Manual first, Gossip and Redial last), then by arrival.
 *
 * **Decides, never acts**: no QObject, no socket, no timer, no signal.
 * request() and takeDue() return decisions, and msecsUntilNextDue() says
 * when the caller's own single-shot timer should ask again. This is what
 * keeps it free of re-entrancy: a dial that fails synchronously inside the
 * caller's own dialing code reports its end (noteDialEnded()) after
 * request() has already returned.
 *
 * **No dial is one-shot**: a dial that is not discovery-driven and ends
 * without a handshake is queued again under a per-address backoff --
 * dialBackoffFirstMsecs, doubling, jittered -- and at
 * dialBackoffCapMsecs the address becomes **on-demand only**: no
 * proactive reason dials it any more, only Manual and QueuedMessages,
 * at most once per dialOnDemandMinIntervalMsecs. A dial closed before
 * any Hello (busy, or blocked: they look the same) has its own curve
 * first -- a jittered dialBusyRetryMinMsecs-dialBusyRetryMaxMsecs, the
 * window doubling at each consecutive busy until it reaches the
 * ordinary backoff and merges into it. One rule covers the crowded
 * address (300 spokes behind one host, busy many times, all get in) and
 * the peer that blocked us (which must not be dialed every few seconds
 * for ever). A discovery dial is never retried: the next announcement
 * is its retry. **A discovery request merged with a proactive one keeps
 * the proactive reason** (mergedReason()): the announcement may let the
 * dial leave at once, but its failure is still retried -- the next
 * announcement may never come, the peer's being a renewal, which dials
 * nobody. A handshake forgets the address's history. The
 * per-address state is bounded in entries and in age, since gossip is
 * untrusted input.
 *
 * **Per-prefix reachability**: the proactive reasons also ask a
 * PrefixReachabilityMemory, fed by every outbound dial's end -- a
 * Filtered prefix drops them, an Unknown one lets one probe through at
 * a time and holds the rest in the queue until it learns something.
 *
 * **A network change forgets everything learned** (forgetNetwork()): the
 * queue, every address's backoff and the prefix memory, since a verdict
 * learned on another network is stale on this one. A dial still in flight
 * from the old network ends into nothing: its outcome is dropped.
 *
 * **Monotonic time only, injected** (the wall clock can jump): every
 * token, not-before and age is read from the clock given to the
 * constructor, and so is the jitter's random source, so a test
 * drives both.
 */
class SmartDialer
{
public:
  /**
   * @enum Decision
   * @brief What request() decided; the only thing the caller has to act on.
   */
  enum class Decision
  {
    DialNow,       /**< Start the dial now: a token and an in-flight slot are already taken for it. */
    Queued,        /**< Now waiting in the queue: takeDue() hands it out when its turn comes. */
    AlreadyQueued, /**< The address was already waiting; the request may have promoted it, and adds nothing else. */
    Dropped        /**< Not dialed and not queued: the queue is full of dials that matter more, or the address is on-demand only and this is not an on-demand reason (or its on-demand floor has not passed). */
  };

  /**
   * @enum EndVerdict
   * @brief What noteDialEnded() made of an ended dial.
   */
  enum class EndVerdict
  {
    Settled,        /**< Nothing follows: a handshake, a discovery dial, or a dial we ended ourselves. */
    RetryScheduled, /**< Queued again under the busy curve or the backoff. */
    GaveUp          /**< The backoff reached its cap: the address is on-demand only from now on. */
  };

  /**
   * @struct Dial
   * @brief One dial takeDue() lets through.
   */
  /**
   * @enum Recheck
   * @brief The caller's facts about a queued dial when its turn comes -- see takeDue().
   */
  enum class Recheck
  {
    Dial,     /**< Still worth a dial: it goes now, if the budget allows. */
    Drop,     /**< No longer wanted: connected (a real link), blocked, a retired link's address. */
    Postpone  /**< Not now, but not settled either: a connection there is still connecting or handshaking, and may yet fail. */
  };

  struct Dial
  {
    NetworkAddress address;
    DialReason reason;
    bool isRetry{ false }; /**< Queued by noteDialEnded() rather than by a request. */
    QUuid peerUuid;        /**< The peer the dial is for, when its request named one; null for a retry, or a request that did not know. */
  };

  /** @brief Which network a dial started on -- see forgetNetwork(); the caller keeps it with the dial and hands it back to noteDialEnded(). */
  [[nodiscard]] quint64 networkGeneration() const noexcept;

  /**
   * @brief The network changed (another NetworkFingerprint): forgets the queue, every address's history and the prefix memory.
   *
   * In-flight dials still end through noteDialEnded(), which frees their
   * slots and learns nothing from them.
   */
  void forgetNetwork();

  /** @brief Our own interfaces' subnets, which key an address inside them (PrefixReachabilityMemory). */
  void setOwnSubnets( const QList<QNetworkAddressEntry>& own_subnets );

  /** @brief What the prefix memory holds for address's prefix. */
  [[nodiscard]] PrefixReachabilityMemory::State prefixStateOf( const QHostAddress& address ) const;

  /** @brief PrefixReachabilityMemory::prefixOf(): the prefix key of address -- also what SmartSilenceJudge's "diverse witnesses" are measured by. */
  [[nodiscard]] QString prefixOf( const QHostAddress& address ) const;

  /** @brief How many prefixes the memory holds in state. */
  [[nodiscard]] int prefixCount( PrefixReachabilityMemory::State state ) const;

  /** @brief PrefixReachabilityMemory::prefixComputations(), for the test that the queue does not recompute keys. */
  [[nodiscard]] quint64 prefixComputations() const noexcept;

  using MonotonicClock = std::function<qint64()>;
  using RandomBelow = std::function<quint32( quint32 )>;

  /**
   * @brief Builds a dialer with a full bucket.
   * @param config The numbers in force.
   * @param monotonic_msecs Milliseconds on a monotonic clock -- never the wall clock.
   * @param random_below A uniform random integer in [0, bound) for any bound > 0; used for the jitter alone.
   */
  SmartDialer( const DialConfig& config, MonotonicClock monotonic_msecs, RandomBelow random_below );

  SmartDialer( const SmartDialer& ) = delete;
  SmartDialer& operator=( const SmartDialer& ) = delete;
  SmartDialer( SmartDialer&& ) = delete;
  SmartDialer& operator=( SmartDialer&& ) = delete;

  /** @brief Takes new numbers; the bucket keeps its tokens, clamped to the new burst. */
  void setConfig( const DialConfig& config );
  [[nodiscard]] const DialConfig& config() const noexcept;

  /**
   * @brief Asks for one dial.
   * **A proactive reason never jumps a backoff**: KnownAddress, Gossip and
   * Redial wait for the address's retry time, and are dropped once it is
   * on-demand only. Manual never waits for a backoff; QueuedMessages waits
   * only for its own floor, dialOnDemandMinIntervalMsecs.
   * @param address Where; the caller already checked it is worth dialing now (not blocked, not connected).
   * @param reason What kind of dial it is.
   * @param dialed_reason Set on DialNow when not null: the reason the dial carries, which an entry already queued for the address may have decided (mergedReason()); the caller starts the dial, and later ends it, with this one.
   * @param peer_uuid The peer the dial is for, if the caller knows it: kept with a queued entry and handed back in its Dial, for the caller's recheck.
   * @return See Decision.
   */
  [[nodiscard]] Decision request( const NetworkAddress& address, DialReason reason, DialReason* dialed_reason = nullptr, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief The reason one dial carries when two reasons ask for the same address: the more urgent, except that a proactive one beats Discovery.
   *
   * **Deliberately not the plain more urgent one**: Discovery outranks the
   * proactive reasons in the queue but is never retried, so a retry
   * waiting under its backoff and an announcement of the same address
   * would otherwise become one dial whose failure ends the chain for good.
   * @param queued The reason already there: a queued entry's, or a dial in flight.
   * @param asked The reason of the new request.
   * @return The reason the one dial carries from now on.
   */
  [[nodiscard]] static DialReason mergedReason( DialReason queued, DialReason asked ) noexcept;

  /** @brief KnownAddress, Gossip and Redial: dials nobody is waiting for, which respect the backoff and stop at its cap. */
  [[nodiscard]] static bool isProactive( DialReason reason ) noexcept;

  /**
   * @brief Hands out every queued dial whose turn has come, in priority order, while the budget lasts.
   *
   * **Every entry is checked again before it leaves**: seconds may have
   * passed since its request, and the peer has usually connected by
   * itself in the meantime. An entry the caller no longer wants is
   * dropped and costs nothing.
   *
   * **Postponed, not dropped, while the address is only half taken**: a
   * connection there that is still connecting or handshaking -- the
   * legacy bridge's own retry of a busy native hub among them -- may
   * fail, and a retry dropped for it would end the chain for good, the
   * silent loss the retry chain exists to end. A postponed entry is
   * asked again dialBusyRetryMinMsecs later, for at most
   * dialQueueEntryMaxAgeMsecs after it first came due -- not after it
   * was queued: a retry is queued a whole backoff before its turn --
   * then dropped.
   * @param recheck The caller's facts about an address right now.
   * @return The dials to start now; a token and an in-flight slot are already taken for each.
   */
  [[nodiscard]] QList<Dial> takeDue( const std::function<Recheck( const Dial& )>& recheck );

  /**
   * @brief How long until takeDue() may have something to hand out.
   *
   * Drops, on the way, the entries the prefix memory will never let
   * through (their prefix turned Filtered while they waited), as takeDue()
   * would: no timer would ever come back for them.
   * @return 0 for "now", std::nullopt when nothing is queued or the in-flight cap is full (then only noteDialEnded() changes that).
   */
  [[nodiscard]] std::optional<qint64> msecsUntilNextDue();

  /**
   * @brief One dial this dialer let through has ended, whatever the end: its in-flight slot is free again, and a retry follows if one is due.
   * @param address Where it went.
   * @param reason What it was dialed for; a retry keeps it.
   * @param outcome How it ended (classifyDialEnd()), or std::nullopt when we ended it ourselves.
   * @param network_generation networkGeneration() when the dial started; an older one frees the slot and teaches nothing.
   * @return See EndVerdict.
   */
  EndVerdict noteDialEnded( const NetworkAddress& address, DialReason reason, std::optional<DialOutcome> outcome, quint64 network_generation );

  /**
   * @brief Tells the dialer how many peers are online now, for the discovery answer's jitter.
   * @param online_peers Peers with an announced connection right now.
   */
  void noteOnlinePeers( int online_peers );

  /** @brief Forgets the whole queue -- the network went down, or the manager stops. In-flight dials still end through noteDialEnded(). */
  void clearQueue();

  [[nodiscard]] int inFlight() const noexcept;
  [[nodiscard]] int queueDepth() const noexcept;

  /** @brief Addresses whose backoff/busy history is remembered -- bounded by dialAddressStateMaxEntries and dialAddressStateMaxAgeMsecs. */
  [[nodiscard]] int addressStateCount() const noexcept;

  /** @brief True once the address's backoff reached its cap -- see the class comment. */
  [[nodiscard]] bool isOnDemandOnly( const NetworkAddress& address ) const;

private:
  struct Entry
  {
    NetworkAddress address;
    DialReason reason;
    qint64 firstDueMsecs;  /**< When it could first leave; the queue's maximum age runs from here. */
    qint64 notBeforeMsecs; /**< When it may leave next; a postponement moves it, firstDueMsecs stays. */
    quint64 sequence;
    bool isRetry;
    bool announced;        /**< A Discovery request asked for it: the prefix memory never holds it back, whatever reason it carries now (mergedReason()). */
    QString prefixKey;     /**< PrefixReachabilityMemory::prefixOf() of the address, computed once when queued. */
    QUuid peerUuid;        /**< See Dial::peerUuid; the latest request that named one wins. */
  };

  /** One address's history since its last handshake. */
  struct AddressState
  {
    int busyStreak{ 0 };            /**< Consecutive ClosedBeforeHello ends. */
    qint64 backoffMsecs{ 0 };       /**< The ordinary backoff's current step; 0 before the first. */
    qint64 retryAtMsecs{ 0 };       /**< A proactive request waits until then. */
    bool onDemandOnly{ false };     /**< The backoff reached its cap. */
    qint64 lastOnDemandDialMsecs{ -1 }; /**< When a Manual or QueuedMessages dial last left for it; -1 never. */
    qint64 touchedMsecs{ 0 };       /**< Last use -- for the age and size bounds. */
  };

  [[nodiscard]] static QString keyOf( const NetworkAddress& address );
  [[nodiscard]] qint64 jitterBetween( qint64 low_msecs, qint64 high_msecs );
  [[nodiscard]] qint64 earliestFor( DialReason reason, const AddressState* state, qint64 now_msecs ) const;
  void noteDialLeaving( const NetworkAddress& address, DialReason reason, qint64 now_msecs, bool is_retry );
  void pruneAddressStates( qint64 now_msecs );
  [[nodiscard]] bool makeRoomFor( DialReason reason );
  void enqueue( const NetworkAddress& address, DialReason reason, qint64 not_before_msecs, bool is_retry, bool announced = false, const QUuid& peer_uuid = QUuid() );

  void refill( qint64 now_msecs );
  [[nodiscard]] bool hasBudget() const noexcept;
  void takeBudget() noexcept;
  void dropExpired( qint64 now_msecs );
  [[nodiscard]] qint64 discoveryJitterMsecs( qint64 now_msecs );
  [[nodiscard]] int indexOf( const NetworkAddress& address ) const;
  [[nodiscard]] bool isDueEntryAhead( DialReason reason, qint64 now_msecs ) const;
  /** @brief For a proactive reason, what the prefix memory says; Dial for any other. */
  [[nodiscard]] PrefixReachabilityMemory::Verdict prefixVerdictFor( const NetworkAddress& address, DialReason reason, qint64 now_msecs ) const;
  /** @brief prefixVerdictFor() for a queued entry, from the key it keeps: no prefix computed. */
  [[nodiscard]] PrefixReachabilityMemory::Verdict prefixVerdictFor( const Entry& entry, qint64 now_msecs ) const;
  /** @brief A dial leaves (request or dequeue): the per-address and per-prefix bookkeeping of its start. */
  void noteDialStarting( const NetworkAddress& address, DialReason reason, qint64 now_msecs, bool is_retry );

  DialConfig m_config;
  MonotonicClock m_now;
  RandomBelow m_randomBelow;

  double m_tokens{ 0.0 };
  qint64 m_lastRefillMsecs{ 0 };
  int m_inFlight{ 0 };

  QList<Entry> m_queue;
  QHash<QString, AddressState> m_addressStates;
  /** No address state ages out before then: the age pass is skipped until it (not a full pass per request). */
  qint64 m_addressStatesExpireFromMsecs{ std::numeric_limits<qint64>::min() };
  PrefixReachabilityMemory m_prefixes;
  quint64 m_networkGeneration{ 0 };
  quint64 m_nextSequence{ 0 };

  int m_onlinePeers{ 0 };
  int m_peakOnlinePeers{ 0 };
  qint64 m_peakOnlinePeersAtMsecs{ 0 };
};

#endif // MM_SMARTDIALER_H
