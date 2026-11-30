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

#ifndef MM_SMARTHELLOREFUSALS_H
#define MM_SMARTHELLOREFUSALS_H

#include <QHash>
#include <QHostAddress>

/**
 * @class SmartHelloRefusals
 * @brief Counts the inbound Hellos that did not open under the network password, per remote host, and says when to warn and when to slow a host down.
 *
 * A Hello that does not open is answered the same way whoever sent it
 * (random bytes, then the close), so the count is the only place where
 * "one PC still has the old password" and "someone is guessing" can be
 * seen. Each host has a **window** that starts at its first refusal and
 * lasts Params::windowMsecs; a refusal after it starts a new one.
 *
 * **One warning per host per window**: the refusal that reaches
 * Params::warnCount in a window is the one Verdict::isWarning marks --
 * never every refusal past it, so a host that keeps trying cannot flood
 * the log.
 *
 * **The same count slows a host that insists** (isInsisting()): from
 * warnCount on, until its window ends, NetworkManager holds each refusal
 * to that host for a while and lets it only one handshake at a time. A
 * right password is never held -- the Hello opens and nothing here is
 * asked -- so a device whose password was just corrected links at once.
 *
 * **Bounded** by Params::maxHosts: a new host past it takes the place of
 * an expired window first, else of the oldest one. Spoofed addresses
 * cannot fill it -- a counted Hello needs a completed TCP connect.
 *
 * **Decides, never acts**: a pure object on the network thread, the clock
 * passed in.
 */
class SmartHelloRefusals
{
public:
  /**
   * @struct Params
   * @brief The numbers, from KeepaliveConfig's `[Scaling]` names.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Params
  {
    qint64 windowMsecs{ 600000 }; /**< A host's window: from its first refusal, this long. */
    int warnCount{ 10 };          /**< Refusals in one window that warn once and make the host insisting; 0 turns both off (still counted). */
    int maxHosts{ 1024 };         /**< Hosts tracked at most. */
  };

  /**
   * @struct Verdict
   * @brief What one refusal means.
   *
   * **Deliberately bare camelCase fields**: a plain data holder.
   */
  struct Verdict
  {
    int count{ 0 };           /**< Refusals of this host in its current window, this one included. */
    bool isWarning{ false };  /**< This refusal reached warnCount: the one warning of the window. */
  };

  SmartHelloRefusals() = default;

  SmartHelloRefusals( const SmartHelloRefusals& ) = delete;
  SmartHelloRefusals& operator=( const SmartHelloRefusals& ) = delete;
  SmartHelloRefusals( SmartHelloRefusals&& ) = delete;
  SmartHelloRefusals& operator=( SmartHelloRefusals&& ) = delete;

  /**
   * @brief Counts one Hello from host that did not open.
   * @param host The remote host, normalized by the caller (an IPv4-mapped IPv6 address as IPv4).
   * @param now_msecs A monotonic clock.
   * @param params The numbers in force now.
   */
  [[nodiscard]] Verdict noteRefused( const QHostAddress& host, qint64 now_msecs, const Params& params );

  /** @brief True while host's current window holds warnCount refusals or more; never with warnCount 0. */
  [[nodiscard]] bool isInsisting( const QHostAddress& host, qint64 now_msecs, const Params& params ) const;

  /** @brief How many hosts are tracked -- exposed for the bound's own test. */
  [[nodiscard]] inline int size() const noexcept;

private:
  /**
   * @struct Window
   * @brief One host's current window.
   */
  struct Window
  {
    qint64 startMsecs{ 0 };
    int count{ 0 };
  };

  /** Makes room for one more host: an expired window first, else the oldest. */
  void evictOne( qint64 now_msecs, const Params& params );

  QHash<QHostAddress, Window> m_windows; /**< Bounded by Params::maxHosts. */
};

inline int SmartHelloRefusals::size() const noexcept { return static_cast<int>( m_windows.size() ); }

#endif // MM_SMARTHELLOREFUSALS_H
