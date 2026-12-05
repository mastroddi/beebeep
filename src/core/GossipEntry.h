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

#ifndef MM_GOSSIPENTRY_H
#define MM_GOSSIPENTRY_H

#include "NetworkAddress.h"

#include <QByteArray>
#include <QUuid>

/**
 * @struct GossipEntry
 * @brief One reported peer inside a GossipPayload.
 *
 * The peer's own persistent QUuid -- **never a VNumber**: a VNumber is a
 * per-installation-local id, seeded independently by each node's own
 * VNumberManager from its own database, so a VNumber gossiped from one
 * node means nothing (or, worse, collides with an unrelated peer) on the
 * receiving node. This is exactly the problem GroupPayload's own member/
 * admin uuid lists already solve for group membership (see that class's
 * own comment) -- GossipEntry follows the identical convention. A
 * receiving Core resolves userUuid to its own local VNumber via
 * resolveOrMintUserId(), the same helper GroupPayload translation already
 * uses, before ever touching RelayRoutingTable or any other VNumber-keyed
 * state; see Core::onGossipMessageReceived()/pushConnectTimeGossip().
 *
 * Also carries the NetworkAddress this gossiping node last knew to reach
 * that peer directly.
 *
 * **e2ePublicKey**: the gossiping node's own cached copy of that peer's
 * raw X25519 E2E public key -- populated only when the gossiping node
 * actually has one cached (from a prior direct UserIdentity exchange
 * with that peer), left empty otherwise. This is the "fast path": a
 * public key is not secret, so piggybacking an already-known one here
 * lets the receiving node potentially pin it before ever directly
 * talking to that peer itself, rather than waiting for a relayed
 * key-offer/key-reply round trip.
 *
 * **withdrawn**: when true, this entry takes a route *back*: the
 * gossiping node has just lost its direct link to userUuid, so the
 * receiver must stop using it as a relay toward that user.
 * address/e2ePublicKey carry no meaning on a withdrawn entry. On the
 * wire it is bit 0 of a byte of flags (WireFlags), the other bits a later
 * build's. One
 * message type for both directions on purpose -- a later re-announcement
 * is just an ordinary entry again, and TCP keeps both in order on the
 * same connection.
 *
 * Plain data holder with no invariants of its own to protect.
 */
struct GossipEntry
{
  QUuid userUuid;
  NetworkAddress address;
  QByteArray e2ePublicKey;
  bool withdrawn = false;
  /**
   * Only on a withdrawn entry: the reporter, linked to both, says the
   * receiver and userUuid share no circle -- why the route is taken back.
   * Bit 1 of the flags byte, so a reader that keeps bit 0 alone still
   * takes the route back. A later ordinary entry about userUuid undoes
   * it. Sent only about a peer the receiver already knows (a fellow
   * member of a group, or one it was told about in sight), and it reveals
   * nothing the Announce's tokens do not: that the two share no circle.
   */
  bool outOfSight = false;
};

#endif // MM_GOSSIPENTRY_H
