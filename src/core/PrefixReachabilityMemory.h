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

#ifndef MM_PREFIXREACHABILITYMEMORY_H
#define MM_PREFIXREACHABILITYMEMORY_H

#include "DialConfig.h"
#include "DialOutcome.h"
#include "NetworkAddress.h"

#include <QHash>
#include <QList>
#include <QNetworkAddressEntry>
#include <QSet>
#include <QString>

#include <limits>
#include <optional>

/**
 * @class PrefixReachabilityMemory
 * @brief What this node has learned about reaching each network prefix: Unknown, Good or Filtered.
 *
 * Self-learned from how dials end, and consulted only for the proactive
 * reasons (Gossip, KnownAddress, Redial): a dial somebody needs --
 * Manual, QueuedMessages, a discovery answer -- never asks it.
 *
 * **The rules**: a handshake of an outbound dial of **any** reason
 * marks its prefix Good -- an inbound connection never does, a stateful
 * firewall lets those through one way only -- and **Good is sticky**:
 * timeouts after a success never count. Only a Timeout counts against a
 * prefix (silence is the firewall's signature; Refused and Unreachable
 * are a host, not a path). An Unknown prefix gets **one proactive probe
 * at a time** until a success or timeouts from
 * prefixFilteredAfterTimeouts **distinct hosts** (a switched-off host
 * whose saved address is retried and dialed on demand counts once, not
 * once per dial). **"Each to a different address" needs no rule of its
 * own**: a probe that failed puts its address under SmartDialer's
 * backoff (15-30 s at least), so the other addresses queued in that
 * prefix, due at once, are probed first -- a single switched-off host
 * cannot keep the prefix Unknown for ever. A hard "never the same
 * address twice" was tried and rejected: it overrode the backoff of the
 * one saved address of a peer in its own prefix, which then was never
 * retried at all. A Filtered prefix gets one proactive probe every
 * prefixFilteredProbeMsecs, and a success there clears it.
 *
 * **Our own subnets are not special**: a client-isolated Wi-Fi is exactly
 * an own subnet where nobody answers, and it must stop being dialed
 * proactively; its first colleague who switches on is a discovery
 * success that marks it Good again.
 *
 * **The key**: for an address inside one of our own interfaces' subnets,
 * that subnet; otherwise IPv4 /24, IPv6 /64 -- a guess, since a remote
 * mask cannot be known, and the guess only decides how fast the memory
 * learns. **In memory only**, bounded in entries and in age (gossip is
 * untrusted input), and forgotten whole when the network changes.
 *
 * **No clock of its own**: every call that needs the time takes it, read
 * by the caller from its injected monotonic clock.
 */
class PrefixReachabilityMemory
{
public:
  /**
   * @enum State
   * @brief What is known about one prefix.
   */
  enum class State
  {
    Unknown,  /**< Never reached, not yet written off: one probe at a time. */
    Good,     /**< An outbound dial there completed a handshake: proactive dials allowed. */
    Filtered  /**< prefixFilteredAfterTimeouts distinct hosts timed out and no success: one probe every prefixFilteredProbeMsecs. */
  };

  /**
   * @enum Verdict
   * @brief What a proactive dial to an address may do now.
   */
  enum class Verdict
  {
    Dial,  /**< Go (and, in an Unknown or Filtered prefix, this dial is the probe: call noteProbeStarted()). */
    Wait,  /**< Not now: a probe is already in flight in this Unknown prefix. */
    Never  /**< Filtered, and its probe is not due: on demand only. */
  };

  explicit PrefixReachabilityMemory( const DialConfig& config = DialConfig() );

  PrefixReachabilityMemory( const PrefixReachabilityMemory& ) = delete;
  PrefixReachabilityMemory& operator=( const PrefixReachabilityMemory& ) = delete;
  PrefixReachabilityMemory( PrefixReachabilityMemory&& ) = delete;
  PrefixReachabilityMemory& operator=( PrefixReachabilityMemory&& ) = delete;

  void setConfig( const DialConfig& config );

  /** @brief Our own interfaces' addresses and masks: an address inside one of them is keyed by that subnet. */
  void setOwnSubnets( const QList<QNetworkAddressEntry>& own_subnets );

  /** @brief The prefix address belongs to, as text ("192.168.2.0/24"). */
  [[nodiscard]] QString prefixOf( const QHostAddress& address ) const;

  /** @brief What is known about address's prefix; Unknown for a prefix never seen. */
  [[nodiscard]] State stateOf( const QHostAddress& address ) const;

  /**
   * @brief Whether a proactive dial to address may go now.
   * @param address The address to dial; its prefix is what the memory keeps.
   * @param now_msecs Monotonic milliseconds.
   */
  [[nodiscard]] Verdict verdictFor( const NetworkAddress& address, qint64 now_msecs ) const;

  /**
   * @brief verdictFor() for a prefix key prefixOf() already computed: a hash lookup, nothing built.
   *
   * **Why it exists**: SmartDialer asks the verdict of every queued entry
   * on every request, and prefixOf() builds strings and parses a subnet; a
   * queue near its thousand entries in a dial storm would pay that a
   * thousand times per request. Each entry keeps its key.
   */
  [[nodiscard]] Verdict verdictForKey( const QString& prefix_key, qint64 now_msecs ) const;

  /** @brief How many times prefixOf() has run -- the test seam for "a key per entry, not per look". */
  [[nodiscard]] quint64 prefixComputations() const noexcept;

  /** @brief A proactive dial verdictFor() let through in an Unknown or Filtered prefix has started: it is that prefix's probe in flight. */
  void noteProbeStarted( const NetworkAddress& address, qint64 now_msecs );

  /**
   * @brief An outbound dial of any reason has ended: learns from it, and ends the prefix's probe if this was it.
   * @param address The address that was dialed.
   * @param outcome How it ended; std::nullopt (we ended it) teaches nothing but still ends the probe.
   * @param now_msecs Monotonic milliseconds.
   */
  void noteDialEnded( const NetworkAddress& address, std::optional<DialOutcome> outcome, qint64 now_msecs );

  /** @brief Forgets every prefix -- the network changed, and a verdict learned on another one is stale here. */
  void forget();

  [[nodiscard]] int prefixCount() const noexcept;
  [[nodiscard]] int prefixCount( State state ) const;

private:
  struct Prefix
  {
    State state{ State::Unknown };
    QSet<QString> timedOutAddresses; /**< Unknown only: the distinct hosts that timed out; one dead host counts once, whatever retries or demand dial it. */
    std::optional<QString> probeInFlight; /**< The address (as text) of the probe in flight, if any. */
    qint64 lastProbeAtMsecs{ -1 };        /**< Filtered only: when its last probe left. */
    qint64 touchedMsecs{ 0 };
  };

  void prune( qint64 now_msecs );

  DialConfig m_config;
  QList<QNetworkAddressEntry> m_ownSubnets;
  QHash<QString, Prefix> m_prefixes;
  mutable quint64 m_prefixComputations{ 0 };
  /** No prefix ages out before then: the age pass is skipped until it. */
  qint64 m_prefixesExpireFromMsecs{ std::numeric_limits<qint64>::min() };
};

#endif // MM_PREFIXREACHABILITYMEMORY_H
