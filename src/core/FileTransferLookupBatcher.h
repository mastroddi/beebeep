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

#ifndef MM_FILETRANSFERLOOKUPBATCHER_H
#define MM_FILETRANSFERLOOKUPBATCHER_H

#include "CoreTypes.h"
#include "FileTransferRecord.h"

#include <QHash>
#include <QList>
#include <QPair>
#include <QUuid>

/**
 * @brief Collects the file_transfers rows Core must read because a peer sent something for a transfer no longer in memory, so that one database task reads many.
 *
 * Two kinds, one per direction: a **Send** row whose receiver sent its
 * final acknowledgement while the send was not active (paused by a lost
 * link or by a user, or left by a restart), and a **Receive** row for
 * which a chunk arrived with no download active (the sender streaming a
 * transfer this side already completed). A reconnect brings the final
 * acks of a week of downloads at once; one read each would queue that
 * many database tasks ahead of the chat saves.
 *
 * A message id is collected once per (peer, direction) until its answer
 * comes back: the chunks of one window, or the same ack sent twice, cost
 * nothing more. Each id keeps the highest offset added for it (an ack's
 * acknowledged offset; 0 for a chunk), handed back with the answer: only
 * the row knows the file size an ack must reach. **Bounded per peer and direction**, what is collected and
 * in flight together: c_maxSendLookupsPerPeer and
 * c_maxReceiveLookupsPerPeer. Beyond them an id is dropped and counted
 * (droppedCount()) -- a final ack dropped comes back at the next
 * connection, a stray chunk with the next window, and random ids from a
 * buggy or hostile contact cost at most that many reads at a time.
 *
 * **Deliberately not Smart**: it decides nothing about a transfer, it
 * only groups reads; Core acts on what they return.
 */
class FileTransferLookupBatcher
{
public:
  /** @brief The final acks of one peer's completed downloads a reconnect can bring at once: a week of downloads from one contact fits. */
  static constexpr int c_maxSendLookupsPerPeer = 256;
  /** @brief Stray chunks: one window's message id per transfer, a few transfers per peer. */
  static constexpr int c_maxReceiveLookupsPerPeer = 4;
  /** @brief How long a collection stays open before its reads leave: the acks of one burst arrive as separate events. */
  static constexpr int c_collectWindowMsecs = 50;

  /** @brief What add() did with one message id. */
  enum class Outcome
  {
    Collected,      /**< New: it rides the next batch. */
    AlreadyPending, /**< Already collected or in flight for this peer and direction. */
    Dropped         /**< Over the per-peer bound: not read, counted. */
  };

  /** @brief The reads of one peer and direction, ready for one database task. */
  struct Batch
  {
    VNumber peerId{ 0 };
    FileTransferRecord::Direction direction{ FileTransferRecord::Direction::Send };
    QList<QUuid> messageIds;
  };

  FileTransferLookupBatcher() = default;
  FileTransferLookupBatcher( const FileTransferLookupBatcher& ) = delete;
  FileTransferLookupBatcher& operator=( const FileTransferLookupBatcher& ) = delete;
  FileTransferLookupBatcher( FileTransferLookupBatcher&& ) = delete;
  FileTransferLookupBatcher& operator=( FileTransferLookupBatcher&& ) = delete;

  /** @brief Collects message_id for peer_id and direction, unless it is already pending there (then only its offset rises) or over the bound. */
  Outcome add( VNumber peer_id, FileTransferRecord::Direction direction, const QUuid& message_id, FileSizeType offset );

  /** @brief True while something is collected and not yet taken -- a caller schedules its flush when this goes from false to true. */
  [[nodiscard]] bool hasCollected() const noexcept { return !m_collected.isEmpty(); }

  /** @brief Every batch collected so far, one per peer and direction; their ids move to in flight. */
  [[nodiscard]] QList<Batch> takeCollected();

  /** @brief The reads of message_ids for peer_id and direction came back: those ids may be collected again. @return The highest offset added for each of them. */
  [[nodiscard]] QHash<QUuid, FileSizeType> answered( VNumber peer_id, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids );

  /** @brief How many ids add() dropped over the bound since this object was built. */
  [[nodiscard]] qint64 droppedCount() const noexcept { return m_droppedCount; }

private:
  using Key = QPair<VNumber, FileTransferRecord::Direction>;

  QHash<Key, QHash<QUuid, FileSizeType>> m_collected;
  QHash<Key, QHash<QUuid, FileSizeType>> m_inFlight;
  qint64 m_droppedCount{ 0 };
};

#endif // MM_FILETRANSFERLOOKUPBATCHER_H
