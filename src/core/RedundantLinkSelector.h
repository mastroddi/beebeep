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

#ifndef MM_REDUNDANTLINKSELECTOR_H
#define MM_REDUNDANTLINKSELECTOR_H

#include "PeerLink.h"

#include <QList>

/**
 * @class RedundantLinkSelector
 * @brief Decides which of one peer's links to retire: the other IP family's links on an interface where both families reach the peer, every link on an already-used path, then the worst links beyond the cap, counted per static key.
 *
 * **Pure, no sockets**: NetworkManager feeds it the PeerLink descriptions
 * of the links it may retire, so the rule is testable with made-up paths
 * that one test machine could never produce.
 *
 * **Both families on one interface are one wire**: `192.168.1.5` and
 * `fe80::1%en0` of the same peer over `en0` are two paths by pathKey(), yet
 * share everything a second path is kept for. When one local interface
 * carries links of both families to the peer, every link of the family not
 * preferred (`[Network] PreferIPv6`) is retired; links on different
 * interfaces are never touched by this. No agreement is needed between the
 * two sides: only one side proposes (NetworkManager::proposeRetiringRedundantLinks()),
 * so with different preferences the proposer's wins.
 *
 * **On one path the newest link stays** (PeerLink::upOrder): a peer that
 * dials a path it already holds has likely lost it, so the older link may be
 * half open, and only the side holding both can tell which is which. With no
 * order to read, the lowest id.
 *
 * **Only links that proved the same static key are redundant with each
 * other** (PeerLink::staticKey): two installations presenting one uuid --
 * a second machine with the same domain account, or someone presenting
 * another's identity -- are two peers on the path, and retiring the lower
 * id would drop the real peer's link half the time. **Deliberately a cap
 * per static key**: it does not know which key is the pinned one (Core's
 * fact, not NetworkManager's), so one key's links never cost another key a
 * place -- an impostor's links ranked better would otherwise push the real
 * peer's out. Among each key's links left, they are ranked by
 * PeerLink::Class, then preferred family first, then link id, and only
 * the best max_links_per_peer stay.
 */
class RedundantLinkSelector
{
public:
  RedundantLinkSelector() = delete;

  /**
   * @brief Returns the ids of the links in links that should be retired.
   * @param links The peer's links still in use (none already being retired), each with a distinct linkId.
   * @param max_links_per_peer How many links may stay for each static key the links proved.
   * @param prefer_ipv6 Whether IPv6 is the family kept where both reach the peer over one interface.
   */
  [[nodiscard]] static QList<quint64> linksToRetire( const QList<PeerLink>& links, int max_links_per_peer, bool prefer_ipv6 );
};

#endif // MM_REDUNDANTLINKSELECTOR_H
