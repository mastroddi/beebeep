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

#ifndef MM_KNOWNADDRESS_H
#define MM_KNOWNADDRESS_H

#include "NetworkAddress.h"

#include <QDateTime>
#include <QMetaType>
#include <QUuid>

/**
 * @struct KnownAddress
 * @brief One row of the `known_addresses` table.
 *
 * Plain data holder with no invariants of its own to protect, same shape
 * as FileTransferRecord. Deliberately keyed by userUuid, never a
 * VNumber -- same rule as everywhere else on disk/wire -- and
 * deliberately its own table, not folded into User/UserProfile: this is
 * connection-layer bookkeeping ("a way we've successfully reached this
 * peer before"), not identity, exactly the same separation
 * FileTransferRecord's own class comment already draws for transfer
 * progress vs. ChatMessage. A single peer can legitimately have more than
 * one row over time (multi-homed, or an IPv6 host with several
 * simultaneously live addresses of different scope) -- (userUuid,
 * networkAddress) together are the real key, last-seen ordering just
 * picks which to try first.
 *
 * **The name, when the address came from one**: a peer reached by a
 * host name the user typed (or a saved row's name, looked up again)
 * keeps that name in hostName, and the next start dials the name, not
 * the address -- an address a name resolved to can change (DHCP on a
 * LAN), the name the user wrote cannot.
 *
 * **A row the person wrote is a choice, not memory**: an address or a
 * name typed on the "+" screen is marked Origin::ByHand and never expires
 * by age (KnownAddressRetention); every other row is Origin::Learned.
 *
 * **Native addresses only in `beebeep.db`**: the legacy bridge keeps the
 * addresses of old BeeBEEP 5.x peers in its own `beelegacy.db`, with this
 * same struct.
 */
struct KnownAddress
{
  /**
   * @brief How the row came to be. Persisted as a number: explicit values, append-only.
   */
  enum class Origin : int
  {
    Learned = 0, /**< A link that simply happened: discovery aside, any dial or inbound connection. */
    ByHand = 1,  /**< A link the person asked for by address or by name (DialReason::Manual). */
    NumOrigins
  };

  QUuid userUuid;             /**< The peer's own persistent identity -- never VNumber, meaningless across a restart/reinstall the way a VNumber would be. */
  NetworkAddress networkAddress; /**< Host + port this installation successfully reached (or was reached from) this peer at. */
  QDateTime lastConnectedAt;  /**< Last time a connection using this exact address succeeded -- last-seen ordering picks which row to retry first. */
  QString hostName;           /**< The host name networkAddress was reached by, looked up again at the next start; empty when it was reached by its address. */
  Origin origin{ Origin::Learned }; /**< Whether the person wrote this row; never lowered once ByHand. */
};

Q_DECLARE_METATYPE( KnownAddress )

#endif // MM_KNOWNADDRESS_H
