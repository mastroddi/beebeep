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

#ifndef MM_SMARTNEWIDENTITYPACE_H
#define MM_SMARTNEWIDENTITYPACE_H

#include "NetworkLimitsConfig.h"

#include <QByteArray>
#include <QHash>
#include <QHostAddress>

#include <functional>

/**
 * @class SmartNewIdentityPace
 * @brief Decides whether a host may bring one more identity this node has no row for: a token bucket per host.
 *
 * Each never-seen uuid a handshake presents makes a user row, saved at
 * once and shown among the Discovered. One host presenting a fresh uuid
 * and key on every connection would make rows without end. The bucket
 * holds `newIdentitiesPerHostBurst` and earns one back every
 * `newIdentityRefillSecs`; a uuid a row already holds never spends from it,
 * so a person known here is never refused by it.
 *
 * **A host is an IPv4 address, or an IPv6 /64** (hostKey()): an IPv6 host
 * picks any address of its /64 at will, so its addresses are one host
 * here. An IPv4-mapped IPv6 address is its IPv4.
 *
 * **Deliberately per host, not global**: a stranger flooding from one
 * address never keeps the colleague on another out. The terminal server or
 * NAT with many people behind one address meets the burst at once, then
 * one a minute until all are in, each only once in its row's lifetime;
 * an administrator raises the burst for it.
 *
 * **Bounded memory**, as SmartStrangerChatPace: a host whose bucket is
 * full again is forgotten whenever a host not kept arrives, and at most
 * c_maxHosts are kept -- a new host while every kept one is still
 * spending is refused until one refills: degraded, never open.
 *
 * **The monotonic clock is injected**. The class decides and never acts.
 */
class SmartNewIdentityPace
{
public:
  /** Milliseconds on a monotonic clock -- QElapsedTimer in production, a counter in tests. */
  using MonotonicClock = std::function<qint64()>;

  /** At most this many hosts are kept: a bound, not a tuning number. */
  static constexpr int c_maxHosts = 4096;

  /**
   * @brief Builds the decision with no host seen yet.
   * @param config The burst and the refill.
   * @param monotonic_msecs The clock every instant is read from.
   */
  SmartNewIdentityPace( const NetworkLimitsConfig& config, MonotonicClock monotonic_msecs );

  SmartNewIdentityPace( const SmartNewIdentityPace& ) = delete;
  SmartNewIdentityPace& operator=( const SmartNewIdentityPace& ) = delete;
  SmartNewIdentityPace( SmartNewIdentityPace&& ) = delete;
  SmartNewIdentityPace& operator=( SmartNewIdentityPace&& ) = delete;

  /** @brief Replaces the numbers; every bucket is judged against them from its next use. */
  void setConfig( const NetworkLimitsConfig& config ) noexcept;

  /**
   * @brief Spends one new identity of host's bucket, if it holds one.
   * @return True if it may be taken; false if it is over the pace, in which case nothing is spent.
   */
  [[nodiscard]] bool trySpend( const QHostAddress& host );

  /**
   * @brief Spends one new identity of the one bucket every stranger met over Bluetooth shares; false if it is over the pace.
   *
   * **Deliberately one for the whole radio**: a Bluetooth address changes at
   * will, so it names no host, and a bucket each would bound nothing.
   */
  [[nodiscard]] bool trySpendOverBluetooth();

  /** @brief The bucket host belongs to: the 4 bytes of an IPv4 address (IPv4-mapped included), the first 8 of an IPv6 one. */
  [[nodiscard]] static QByteArray hostKey( const QHostAddress& host );

  /** @brief How many hosts are kept right now -- exposed for the bound's own test. */
  [[nodiscard]] int trackedHosts() const noexcept;

private:
  /**
   * @struct Bucket
   * @brief One host's tokens, and the instant from which the next one is counted.
   */
  struct Bucket
  {
    int tokens;
    qint64 countedFrom;
  };

  /** @brief trySpend(), for the bucket named key. */
  [[nodiscard]] bool trySpendFrom( const QByteArray& key );
  /** @brief Adds the tokens earned since bucket.countedFrom, never past the burst; true if the bucket is full. */
  bool refill( Bucket& bucket, qint64 now_msecs ) const noexcept;
  /** @brief Forgets every host whose bucket is full again: one not kept starts full anyway. */
  void forgetFullHosts( qint64 now_msecs );

  NetworkLimitsConfig m_config;
  MonotonicClock m_now;
  QHash<QByteArray, Bucket> m_buckets;
};

#endif // MM_SMARTNEWIDENTITYPACE_H
