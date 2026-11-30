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

#ifndef MM_LIVECHANNELPAIRRECORD_H
#define MM_LIVECHANNELPAIRRECORD_H

#include "LiveChannelPath.h"
#include "LiveChannelSendKey.h"

#include <QByteArray>
#include <QUuid>

#include <memory>
#include <optional>

/**
 * @struct LiveChannelPairRecord
 * @brief What UdpLiveChannel keeps on Core's thread for one pair: enough to write its material and answer the host, never the receive key.
 *
 * The mirror of the worker's LiveChannelPeer, for what Core decides:
 * the send key (shared, read for the Start and the Ack( 0 )), our receiver
 * id for the pair (told beside the key), the local fingerprint of the
 * receive key that arrived (whether the pair works both ways, and
 * whether a repeated material is the same key), and the last direct-link
 * fact pushed to the worker, so that only a change is posted.
 */
struct LiveChannelPairRecord
{
  QUuid participant;
  std::shared_ptr<LiveChannelSendKey> sendKey; /**< The very key the worker seals with. */
  quint32 receiverId{ 0 };                     /**< Ours for this pair: minted with the send key, told beside it, never 0. */
  QByteArray receiveFingerprint;               /**< Empty until the peer's material arrived: its key's local fingerprint. */
  std::optional<bool> directLinkPushed;        /**< What the worker was last told; none yet: told at the next refresh. */
  quint32 generation{ 0 };                     /**< Which making of the pair this is: a path the worker tells for an older one is stale. */
};

#endif // MM_LIVECHANNELPAIRRECORD_H
