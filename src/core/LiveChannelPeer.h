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


#ifndef MM_LIVECHANNELPEER_H
#define MM_LIVECHANNELPEER_H

#include "LiveChannelFrame.h"
#include "LiveChannelPath.h"
#include "LiveChannelReceiveKey.h"
#include "LiveChannelSendKey.h"
#include "NetworkAddress.h"

#include <QList>
#include <QUuid>

#include <bitset>
#include <memory>
#include <optional>

/**
 * @struct LiveChannelPeer
 * @brief What UdpLiveChannelWorker keeps for one participant it has a pair with: the two keys, where the peer answers, what was heard, the counters.
 *
 * One per pair of the star (the inviter holds one per participant, a
 * participant one for the inviter), bounded by the session's
 * participants; gone with the channel. Lives on the live channel's
 * thread. **The send key is minted with the pair** and dies with it: a
 * pair made again is a new key. It is shared with the pair's
 * LiveChannelPairRecord on Core's thread, which only reads its key bytes
 * into a Start or an Ack( 0 ) -- one key object, never a copy; only the
 * worker seals, so only the worker moves its counters.
 */
struct LiveChannelPeer
{
  QUuid participant;
  quint32 generation{ 0 };                           /**< The pair record's generation: carried in every path told, so a pair made again ignores its predecessor's. */
  std::shared_ptr<LiveChannelSendKey> sendKey;       /**< Ours towards this peer: minted with the pair, never reset; shared with the pair's record. */
  std::shared_ptr<LiveChannelReceiveKey> receiveKey; /**< The peer's towards us: null until its Start or Ack( 0 ) carried it; handed over by Core, which keeps only its fingerprint, so the worker is its one owner. */
  quint8 sealFormat{ LiveChannelFrame::c_oldestFormat }; /**< The lower of the two sides' newest header format: what we seal at. */
  quint32 receiverId{ 0 };                           /**< Our id 0 for this pair, told in our material; the peer's frames carry one of our 16 (LiveChannelSecretKeys). */
  QList<std::pair<NetworkAddress, int>> idIndexByDestination; /**< Which of the peer's ids our frames to each UDP destination carry: one per path, 1 to 15. */
  int nextIdIndex{ 1 };                              /**< The next unused one; past the last, the last stays. */
  bool idsSpentSaid{ false };                        /**< The log said once that the peer's ids are all used: the last one stays. */
  std::bitset<256> longPending;                      /**< Per stream: the next frame goes long (L), the first after a path change. */
  bool sealRefusedSaid{ false };                     /**< The log said once that the send key refuses to seal. */
  QList<NetworkAddress> endpoints;                   /**< What the peer listed (at most 16): sprayed only while Probing or on a reprobe. */
  std::optional<NetworkAddress> learnedAddress;      /**< Where a fresh authenticated datagram of the peer came from: the only probe target otherwise, and where frames go on UDP. */
  qint64 openedAtMsecs{ -1 };
  qint64 heardAtMsecs{ -1 };
  qint64 peerHearsUsAtMsecs{ -1 };
  qint64 lastSprayAtMsecs{ -1 };
  qint64 lastProbeAtMsecs{ -1 };
  LiveChannelPath path{ LiveChannelPath::None };     /**< What was last decided, so a change is told once. */
  bool directLink{ false };                          /**< A TCP link of our own reaches the peer: the fallback's condition, as Core last pushed it. */

  // Counters (the console's liveChannels; the totals are NetworkStats')
  quint64 sent{ 0 };
  quint64 fallbackSent{ 0 };
  quint64 notSent{ 0 };
  quint64 received{ 0 };
  quint64 fallbackReceived{ 0 };
  quint64 outOfOrder{ 0 };
  quint64 replayed{ 0 };
  quint64 droppedLate{ 0 };
  quint64 authFailed{ 0 };
  quint64 probesSent{ 0 };
  bool receiveKeyRetiredSaid{ false }; ///< The log said once that receiveKey is retired.
};

#endif // MM_LIVECHANNELPEER_H
