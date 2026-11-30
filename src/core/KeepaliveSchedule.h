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

#ifndef MM_KEEPALIVESCHEDULE_H
#define MM_KEEPALIVESCHEDULE_H

#include <QMetaType>
#include <QtGlobal>

/**
 * @class KeepaliveSchedule
 * @brief The keepalive's numbers stretched to the load: how many native connections are open against how many packets per second this node pays for them.
 *
 * The interim budget: interval = **max( pingIdle, 4 x connections /
 * keepaliveBudget )**, an exchange being 4 packets on the wire (Ping,
 * ACK, Pong, ACK). Everything scaled by it stretches by the same factor
 * f = interval / pingIdle -- the idle dead timeout (21 s -> 67.2 s at f
 * = 3.2) and the Ping retry -- except the gap between the two roles,
 * which is **added, not scaled**: the callee pings at interval + (
 * calleePingIdle - pingIdle ), so 5/7 becomes 16/18 and the 2 s that
 * keeps the roles from colliding (one tick plus the worst latency)
 * stays 2 s.
 *
 * **What is never stretched**: the probe on send (2 s to the Ping, 2 s to
 * "not responding") and the dead time after a write that expected an
 * answer (`keepaliveDeadSilenceMsecs`, 21 s) -- ConnectionSocket reads
 * those from its own configuration.
 *
 * **Deliberately a plain value type, not a Smart class**: it computes and
 * chooses nothing. **Computed on every tick, never frozen**
 * (NetworkManager builds one per tick and hands it to every native
 * socket): a count that drops -- a switch reboot, 100 connections to 20 --
 * brings the next tick's interval back to 5 s at once, and every idle
 * socket already past it pings in that tick; twenty Pings in one tick is
 * nothing. The base numbers (pingIdle, retry, dead) stay the socket's own
 * snapshot; only the load, the budget and the callee's base are live.
 *
 * A default-constructed schedule stretches nothing and names no callee
 * base: a socket that was never handed one (a test, the first ticks)
 * behaves as with no budget.
 *
 * **Each end stretches on its own count**: a link runs at the faster
 * side's pace, so where the two ends hold very different numbers of
 * links the busy end's budget would leak -- a hub of 300 links
 * stretched to 48 s, pinged at 5-7 s by small peers. **Closed by the
 * adopted pace**: a Pong carries its sender's interval and the receiver
 * adopts the slower pace for that link
 * (ConnectionSocket::adoptedIntervalMsecs()); this class still computes
 * only our own side's numbers.
 */
class KeepaliveSchedule
{
public:
  /** Packets one keepalive exchange puts on the wire: Ping, its ACK, Pong, its ACK (measured). A property of the protocol, not a tunable number. */
  static constexpr int c_packetsPerExchange = 4;

  KeepaliveSchedule() noexcept = default;

  /**
   * @brief The schedule for this tick.
   * @param native_connections Open, handshaked native ConnectionSockets on this node -- never Bluetooth, never the legacy bridge's.
   * @param budget_packets_per_second The keepalive budget (`keepaliveBudgetPacketsPerSecond`); 0 or less stretches nothing.
   * @param callee_ping_idle_msecs The callee's unstretched threshold (`keepaliveCalleePingIdleMsecs`), live; 0 or less leaves the socket's own.
   * @param max_adopted_interval_msecs The slowest peer pace a link may adopt from a Pong (`keepaliveMaxAdoptedIntervalMsecs`), live; 0 or less leaves the socket's own.
   * @param heard_ping_idle_msecs The idle pace of a link to a peer heard in broadcast (`keepaliveHeardPingIdleMsecs`), live; 0 or less is off.
   */
  KeepaliveSchedule( int native_connections, int budget_packets_per_second, int callee_ping_idle_msecs, int max_adopted_interval_msecs = 0,
                     int heard_ping_idle_msecs = 0 ) noexcept;

  [[nodiscard]] inline int nativeConnections() const noexcept;
  [[nodiscard]] inline int budgetPacketsPerSecond() const noexcept;

  /** @brief The caller's threshold, the keepalive interval itself: max( base, 4 x connections / budget ). */
  [[nodiscard]] qint64 callerPingIdleMsecs( int base_ping_idle_msecs ) const noexcept;

  /**
   * @brief The callee's threshold: the caller's plus the unstretched gap between the two bases.
   * @param base_ping_idle_msecs The caller's base (`keepalivePingIdleMsecs`).
   * @param fallback_callee_ping_idle_msecs The callee's base when this schedule names none (the socket's own configuration).
   */
  [[nodiscard]] qint64 calleePingIdleMsecs( int base_ping_idle_msecs, int fallback_callee_ping_idle_msecs ) const noexcept;

  /** @brief The Ping retry, stretched by the same factor as the interval. */
  [[nodiscard]] qint64 pingRetryMsecs( int base_ping_idle_msecs, int base_ping_retry_msecs ) const noexcept;

  /** @brief The idle dead timeout -- nothing read for this long, whatever was written -- stretched by the same factor: 4.2 x the interval with today's numbers. */
  [[nodiscard]] qint64 idleDeadSilenceMsecs( int base_ping_idle_msecs, int base_dead_silence_msecs ) const noexcept;

  /** @brief The clamp on a pace adopted from a peer's Pong: this schedule's live one, or fallback when it names none. */
  [[nodiscard]] qint64 maxAdoptedIntervalMsecs( int fallback_msecs ) const noexcept;

  /**
   * @brief The idle pace of a link to a peer heard in broadcast; 0 when off.
   *
   * **No fallback to the socket's own configuration**, unlike the two
   * above: whether a peer is heard comes from the same caller as this
   * schedule (NetworkManager, every tick), so a socket never handed one
   * has no heard peer to pace.
   */
  [[nodiscard]] inline qint64 heardPingIdleMsecs() const noexcept;

  /**
   * @brief base_value scaled by interval / base_ping_idle, never below base_value -- how a dead time or a retry follows a link's pace.
   *
   * Static so a link running at an adopted pace scales with the same
   * arithmetic as one running at the schedule's own.
   */
  [[nodiscard]] static qint64 scaled( int base_ping_idle_msecs, qint64 interval_msecs, int base_value ) noexcept;

private:
  /** @brief base_value x interval / base_ping_idle, never below base_value. */
  [[nodiscard]] qint64 stretched( int base_ping_idle_msecs, int base_value ) const noexcept;

  int m_nativeConnections{ 0 };
  int m_budgetPacketsPerSecond{ 0 };
  int m_calleePingIdleMsecs{ 0 };
  int m_maxAdoptedIntervalMsecs{ 0 };
  int m_heardPingIdleMsecs{ 0 };
};

inline int KeepaliveSchedule::nativeConnections() const noexcept { return m_nativeConnections; }
inline int KeepaliveSchedule::budgetPacketsPerSecond() const noexcept { return m_budgetPacketsPerSecond; }
inline qint64 KeepaliveSchedule::heardPingIdleMsecs() const noexcept { return m_heardPingIdleMsecs; }

Q_DECLARE_METATYPE( KeepaliveSchedule )

#endif // MM_KEEPALIVESCHEDULE_H
