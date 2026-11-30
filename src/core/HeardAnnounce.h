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

#ifndef MM_HEARDANNOUNCE_H
#define MM_HEARDANNOUNCE_H

#include "AnnouncePayload.h"
#include "NetworkAddress.h"
#include "PeerLink.h"

#include <QHostAddress>
#include <QMetaType>

/**
 * @struct HeardAnnounce
 * @brief One Announce the network thread accepted, as it crosses to Core's lease table.
 *
 * Sent once per accepted datagram, in a queued signal
 * (NetworkManager::announceHeard()), never the raw bytes: the network
 * thread already unframed, decoded and verified it. What it has not done
 * is compare the carried keys with the pins -- it holds none; that is
 * Core's first step.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct HeardAnnounce
{
  AnnouncePayload announce;                              /**< Decoded and verified under the key it carries. */
  NetworkAddress address;                                /**< The datagram's source host and the TCP port the Announce names: how to reach the peer. */
  int interfaceIndex{ 0 };                               /**< QNetworkInterface::index() of our interface it arrived on; 0 when the OS did not say. */
  QHostAddress destinationAddress;                       /**< The address the datagram was sent to: one of ours, a broadcast or a multicast group; null when the OS did not say. */
  PeerLink::Class interfaceClass{ PeerLink::Class::Other }; /**< What that interface is, for the lease's wireless stretch on anything not wired. */
};

Q_DECLARE_METATYPE( HeardAnnounce )

#endif // MM_HEARDANNOUNCE_H
