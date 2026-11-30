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


#ifndef MM_SMARTHOSTADDRESSCHOICE_H
#define MM_SMARTHOSTADDRESSCHOICE_H

#include <QHostAddress>
#include <QList>

/**
 * @class SmartHostAddressChoice
 * @brief Picks, among the addresses a host name resolved to, the one to reach the host at.
 *
 * A name usually resolves to more than one address: an IPv4 and an IPv6
 * one (Tailscale gives both, `100.x.y.z` and `fd7a:115c:a1e0::...`), or
 * several of one family. The choice:
 *
 * - **Never ourselves**: an address of this machine is skipped whenever
 *   the caller says reaching it would reach this very installation (the
 *   same discovery port, or the same listening port) -- so one file
 *   listing every computer of a group can be copied to all of them. Two
 *   installations on one machine, told apart by their ports, still reach
 *   each other.
 * - **The preferred family first** (`[Network] PreferIPv6`), the other
 *   when the preferred one is missing; within a family the resolver's own
 *   order, which already ranks by the system's address selection rules.
 * - **Never an address no socket can reach**: a null one, or an IPv6
 *   link-local one without the scope that says which interface it is on.
 *
 * Stateless: the caller states the facts, this class answers.
 */
class SmartHostAddressChoice
{
public:
  SmartHostAddressChoice() = delete;

  /**
   * @brief The address to reach a resolved host at, or a null one when none qualifies.
   * @param resolved What the lookup returned, in its order.
   * @param prefer_ipv6 Whether IPv6 goes first.
   * @param own_addresses This machine's addresses when reaching one of them would reach this installation; empty when it would not (another port).
   * @return The address to use; null when the list held only this installation or nothing reachable.
   */
  [[nodiscard]] static QHostAddress choose( const QList<QHostAddress>& resolved, bool prefer_ipv6, const QList<QHostAddress>& own_addresses );

  /** @brief True when address is one of own_addresses, an IPv4-mapped IPv6 form and an IPv6 scope aside. */
  [[nodiscard]] static bool isOwnAddress( const QHostAddress& address, const QList<QHostAddress>& own_addresses );
};

#endif // MM_SMARTHOSTADDRESSCHOICE_H
