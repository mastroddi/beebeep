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

#ifndef MM_MESHSTATS_H
#define MM_MESHSTATS_H

#include "CompactMeshRouter.h"

#include <QtGlobal>

#include <atomic>

/**
 * @class MeshStats
 * @brief Lock-free counters of the Bluetooth mesh pair: frames, bytes and writes each way, the subscriptions confirmed, what the router did with them and the links by kind -- read out by the console's `mesh_stats`.
 *
 * **Shared across threads without moving, as NetworkStats is**: Core owns
 * it, BluetoothManager counts on its own thread, the console reads on
 * Core's; every counter a `std::atomic` with relaxed ordering, since it
 * orders and guards nothing. It only counts: nothing here decides.
 *
 * **Deliberately its own class, not more of NetworkStats**: those count
 * Message frames of every transport; a mesh frame is no Message, and the
 * mesh's own numbers (relayed, dropped as seen, stored) grow here.
 *
 * **The router's counters added as differences** (countRouter()): the
 * router stays pure and counts since it was built, a manager rebuilt
 * starts a new router, and reset() still opens a measurement window. The
 * links are a gauge, not counters: reset() leaves them.
 */
class MeshStats
{
public:
  /** @brief The GATT links up by kind, as last set. **Deliberately bare camelCase fields**: a plain data holder. */
  struct Links
  {
    int mesh{ 0 };     // routed by the mesh, whatever else they carry
    int meshOnly{ 0 }; // of those, carrying no Message connection
    int message{ 0 };  // carrying a Message connection
    int read{ 0 };     // dialed to read a presence
  };

  MeshStats() = default;

  MeshStats( const MeshStats& ) = delete;
  MeshStats& operator=( const MeshStats& ) = delete;
  MeshStats( MeshStats&& ) = delete;
  MeshStats& operator=( MeshStats&& ) = delete;

  /** @brief Counts one frame of frame_bytes handed to a link in writes writes. */
  void countFrameSent( qint64 frame_bytes, qint64 writes ) noexcept;
  /** @brief Counts one frame a link refused: the peer has no mesh pair, or the link went. */
  void countFrameRefused() noexcept;
  /** @brief Counts one write of the mesh pair received. */
  void countWriteReceived() noexcept;
  /** @brief Counts one whole frame of frame_bytes put together from the writes received. */
  void countFrameReceived( qint64 frame_bytes ) noexcept;
  /** @brief Counts one subscription to the mesh notify characteristic confirmed, on either side of a link. */
  void countSubscription() noexcept;
  /** @brief Adds what a router counted between before and after, two of its stats() snapshots. */
  void countRouter( const CompactMeshRouter::Stats& before, const CompactMeshRouter::Stats& after ) noexcept;
  /** @brief The links up now. */
  void setLinks( const Links& links ) noexcept;
  /** @brief Counts one text of ours sent in the compact form, pieces and all: an attempt of the mesh outbox. */
  void countTextSent() noexcept;
  /** @brief Counts one text the mesh outbox gave up: out of attempts or too old, left waiting for a link. */
  void countTextGivenUp() noexcept;
  /** @brief Counts one text of ours acknowledged over the mesh. */
  void countTextDelivered() noexcept;
  /** @brief Counts one contact's text received over the mesh and kept. */
  void countTextReceived() noexcept;
  /** @brief Counts one beep of ours flooded over the mesh. */
  void countBeepSent() noexcept;
  /** @brief Counts one beep of ours the mesh's bucket held back (SmartMeshBeep): it went to the LAN only. */
  void countBeepHeldBack() noexcept;
  /** @brief Counts one contact's beep received over the mesh and kept. */
  void countBeepReceived() noexcept;
  /** @brief Counts one presence of ours written on a link this side keeps for the mesh (CompactLinkPresencePayload). */
  void countLinkPresenceSent() noexcept;
  /** @brief Counts one presence a central wrote on a link this side accepted. */
  void countLinkPresenceReceived() noexcept;
  /** @brief Counts one Message handshake this side started on an accepted link a presence claimed. */
  void countClaimStarted() noexcept;
  /** @brief Counts one such handshake that did not prove the claimed contact: the claim is dropped until the next rotation. */
  void countClaimFailed() noexcept;
  /** @brief Counts one presence on a link not believed: its beacon id already failed a claim in this rotation. */
  void countClaimHeldBack() noexcept;
  /** @brief Counts one scan started again by its watchdog after hearing nothing for bluetoothScanSilenceSecs of listening -- the repeats too, which the log keeps at debug level. */
  void countScanRestart() noexcept;
  /** @brief A write on a link the stack refused after it was queued: a chunk lost. */
  void countWriteLost() noexcept;
  /** @brief A Message connection over Bluetooth ended, having written and received these chunks. */
  void countMessageChunks( quint64 written, quint64 received ) noexcept;

  [[nodiscard]] quint64 framesOut() const noexcept;
  [[nodiscard]] quint64 bytesOut() const noexcept;
  [[nodiscard]] quint64 writesOut() const noexcept;
  [[nodiscard]] quint64 framesRefused() const noexcept;
  [[nodiscard]] quint64 framesIn() const noexcept;
  [[nodiscard]] quint64 bytesIn() const noexcept;
  [[nodiscard]] quint64 writesIn() const noexcept;
  [[nodiscard]] quint64 subscriptions() const noexcept;
  /** @brief What the routers counted, added up; its framesIn is framesIn()'s. */
  [[nodiscard]] CompactMeshRouter::Stats router() const noexcept;
  [[nodiscard]] Links links() const noexcept;
  [[nodiscard]] quint64 textsSent() const noexcept;
  [[nodiscard]] quint64 textsGivenUp() const noexcept;
  [[nodiscard]] quint64 textsDelivered() const noexcept;
  [[nodiscard]] quint64 textsReceived() const noexcept;
  [[nodiscard]] quint64 beepsSent() const noexcept;
  [[nodiscard]] quint64 beepsHeldBack() const noexcept;
  [[nodiscard]] quint64 beepsReceived() const noexcept;
  [[nodiscard]] quint64 linkPresencesSent() const noexcept;
  [[nodiscard]] quint64 linkPresencesReceived() const noexcept;
  [[nodiscard]] quint64 claimsStarted() const noexcept;
  [[nodiscard]] quint64 claimsFailed() const noexcept;
  [[nodiscard]] quint64 claimsHeldBack() const noexcept;
  [[nodiscard]] quint64 scanRestarts() const noexcept;
  [[nodiscard]] quint64 writesLost() const noexcept;
  /** @brief The chunks the Message connections that ended wrote: added at each one's end, not as they go. */
  [[nodiscard]] quint64 messageChunksOut() const noexcept;
  [[nodiscard]] quint64 messageChunksIn() const noexcept;

  /** @brief Zeroes every counter: a new measurement window. */
  void reset() noexcept;

private:
  std::atomic<quint64> m_framesOut{ 0 };
  std::atomic<quint64> m_bytesOut{ 0 };
  std::atomic<quint64> m_writesOut{ 0 };
  std::atomic<quint64> m_framesRefused{ 0 };
  std::atomic<quint64> m_framesIn{ 0 };
  std::atomic<quint64> m_bytesIn{ 0 };
  std::atomic<quint64> m_writesIn{ 0 };
  std::atomic<quint64> m_subscriptions{ 0 };
  std::atomic<quint64> m_malformed{ 0 };
  std::atomic<quint64> m_droppedAsSeen{ 0 };
  std::atomic<quint64> m_deliveredLocally{ 0 };
  std::atomic<quint64> m_notRelayedAtHopZero{ 0 };
  std::atomic<quint64> m_notRelayedWhileOff{ 0 };
  std::atomic<quint64> m_notRelayedOverShare{ 0 };
  std::atomic<quint64> m_droppedOverRate{ 0 };
  std::atomic<quint64> m_droppedOverRatePublic{ 0 };
  std::atomic<quint64> m_droppedOverRateHistory{ 0 };
  std::atomic<quint64> m_droppedOverRateSealed{ 0 };
  std::atomic<quint64> m_droppedStale{ 0 };
  std::atomic<quint64> m_droppedOverSenderRate{ 0 };
  std::atomic<quint64> m_droppedForged{ 0 };
  std::atomic<quint64> m_venueBucketsEvicted{ 0 };
  std::atomic<quint64> m_notRelayedVenuesOff{ 0 };
  std::atomic<quint64> m_notRelayedOverPublicShare{ 0 };
  std::atomic<quint64> m_linkLocal{ 0 };
  std::atomic<quint64> m_relayed{ 0 };
  std::atomic<quint64> m_relaysCancelled{ 0 };
  std::atomic<quint64> m_stored{ 0 };
  std::atomic<quint64> m_pushedToNewLinks{ 0 };
  std::atomic<quint64> m_notStoredEphemeral{ 0 };
  std::atomic<quint64> m_urgentFirst{ 0 };
  std::atomic<quint64> m_squareKept{ 0 };
  std::atomic<quint64> m_squareHaveSent{ 0 };
  std::atomic<quint64> m_squareHaveReceived{ 0 };
  std::atomic<quint64> m_squareHaveIgnored{ 0 };
  std::atomic<quint64> m_squareHaveWhileOff{ 0 };
  std::atomic<quint64> m_squareServed{ 0 };
  std::atomic<quint64> m_squareServedSkipped{ 0 };
  std::atomic<quint64> m_squareServedToUs{ 0 };
  std::atomic<quint64> m_squareHaveNotAnswered{ 0 };
  std::atomic<quint64> m_squareServedOverCap{ 0 };
  std::atomic<quint64> m_droppedSquareFrames{ 0 };
  std::atomic<quint64> m_textsSent{ 0 };
  std::atomic<quint64> m_textsGivenUp{ 0 };
  std::atomic<quint64> m_textsDelivered{ 0 };
  std::atomic<quint64> m_textsReceived{ 0 };
  std::atomic<quint64> m_beepsSent{ 0 };
  std::atomic<quint64> m_beepsHeldBack{ 0 };
  std::atomic<quint64> m_beepsReceived{ 0 };
  std::atomic<quint64> m_linkPresencesSent{ 0 };
  std::atomic<quint64> m_linkPresencesReceived{ 0 };
  std::atomic<quint64> m_claimsStarted{ 0 };
  std::atomic<quint64> m_claimsFailed{ 0 };
  std::atomic<quint64> m_claimsHeldBack{ 0 };
  std::atomic<quint64> m_scanRestarts{ 0 };
  std::atomic<quint64> m_writesLost{ 0 };
  std::atomic<quint64> m_messageChunksOut{ 0 };
  std::atomic<quint64> m_messageChunksIn{ 0 };
  std::atomic<int> m_meshLinks{ 0 };
  std::atomic<int> m_meshOnlyLinks{ 0 };
  std::atomic<int> m_messageLinks{ 0 };
  std::atomic<int> m_readLinks{ 0 };
};

#endif // MM_MESHSTATS_H
