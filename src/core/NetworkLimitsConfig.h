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

#ifndef MM_NETWORKLIMITSCONFIG_H
#define MM_NETWORKLIMITSCONFIG_H

#include <QMetaType>

/**
 * @struct NetworkLimitsConfig
 * @brief How many identified links and new identities this node takes, in one place.
 *
 * A family of scaling numbers like DialConfig, with the same four paths:
 * NetworkLimitsConfigStore names them, `beebeep.rc`'s `[Scaling]` section,
 * `--param=<name>=<value>` and the console's `set_parameter` set them, and
 * `network_stats` reports them. Core holds them, decides the new
 * identities itself and hands the link limits to the network thread
 * (Core::networkLimitsConfigChanged()).
 *
 * **A link proving its user's pinned key is never refused by any of the
 * three**, a Contact's included: the limits bound what strangers and other
 * keys cost, never the people this node already knows. A Contact's link
 * proving another key passes the total and the bucket but **deliberately
 * stays within the per-uuid ceiling**: a Contact's uuid is the one an
 * impostor would claim.
 *
 * **Deliberately bare camelCase fields**: a plain data holder with no
 * invariant of its own, like DialConfig.
 */
struct NetworkLimitsConfig
{
  int maxOtherKeyLinksPerUser{ 4 };     /**< Links of one user id that do not prove its pinned key, every other key together: past it a new one is refused. As many as one installation's own (c_maxLinksPerPeer). */
  int newIdentitiesPerHostBurst{ 32 };  /**< New identities (a uuid no row holds) one host may bring at once: a bucket's size, per IPv4 address or IPv6 /64, and one for everybody met over Bluetooth. Raise it for a terminal server or a NAT with many people behind one address. */
  int newIdentityRefillSecs{ 60 };      /**< Seconds for one new identity to come back to a host's bucket. */
  int maxIdentifiedLinks{ 0 };          /**< Identified links this node holds at most; past it a new one is refused unless it proves a pinned key or is a Contact's. 0: a quarter of the open-file limit obtained at start, at most 1024 (OpenFileLimit). */
};

Q_DECLARE_METATYPE( NetworkLimitsConfig )

#endif // MM_NETWORKLIMITSCONFIG_H
