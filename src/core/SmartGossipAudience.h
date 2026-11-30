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


#ifndef MM_SMARTGOSSIPAUDIENCE_H
#define MM_SMARTGOSSIPAUDIENCE_H

#include <QSet>

/**
 * @class SmartGossipAudience
 * @brief Decides whether a peer is owed the gossip event about another one (its arrival, a new address, its withdrawal).
 *
 * Without this rule the event about X would go to every other linked peer, N-1
 * of them per node, most of the startup burst on a flat LAN where every
 * one of them hears X's own Announce anyway. **Left out: a peer heard
 * first-hand on the same interface as X**, both under their pinned
 * signing keys (the lease's "heard"). Everybody else is sent the event
 * as before: X or the peer heard nowhere (another subnet, a relayed or
 * legacy peer), heard on two different interfaces, or on one the OS did
 * not name (index 0).
 *
 * **Hearing the same broadcast is not reaching the same peer** (client
 * isolation, a host firewall, `--block-address`): a peer wrongly left out
 * learns X from two receiver-side mechanisms, never from this class --
 * "heard, not reached" (SmartHeardUnreached) and the digest, whose
 * expectation counts every relay route the receiver holds (2a, 2b, 2c).
 *
 * **Decides, never acts**: Core hands it the facts (the interfaces each of
 * the two was heard on) and sends what it answers.
 */
class SmartGossipAudience
{
public:
  SmartGossipAudience() = delete;

  /**
   * @brief Whether the recipient is to be sent the event about the subject.
   * @param subject_interfaces Our interfaces the subject (X) is heard on first-hand, under its pinned key; empty for a subject not heard.
   * @param recipient_interfaces The same for the peer the event would go to.
   * @return False only when the two share an interface index other than 0.
   */
  [[nodiscard]] static bool isOwedEvent( const QSet<int>& subject_interfaces, const QSet<int>& recipient_interfaces );
};

#endif // MM_SMARTGOSSIPAUDIENCE_H
