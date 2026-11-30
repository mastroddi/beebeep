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

#ifndef MM_RELAYENVELOPETRACKER_H
#define MM_RELAYENVELOPETRACKER_H

#include "CoreTypes.h"
#include "Message.h"

#include <QHash>
#include <QList>
#include <QUuid>

#include <optional>

/**
 * @class RelayEnvelopeTracker
 * @brief Short-lived memory of the relay envelopes this node recently handed to a next hop, so a RelayRefusal can be matched to one.
 *
 * One entry per envelopeId: which final recipient, which hop it was handed
 * to, and either the peer it came from (this node only forwarded it) or the
 * original message (this node originated it, so it can re-route it).
 *
 * **Bounded on purpose, both ways**: an entry expires after a fixed number
 * of ticks (a refusal that late is no longer worth acting on -- the ack
 * retry has taken over by then), and at most a fixed number of entries are
 * kept, oldest evicted first. Losing an entry only means a late refusal is
 * ignored, which is exactly how things worked before refusals existed.
 * **The default cap is sized for a burst through one hop**: 15 messages to
 * a group of 60 split by one relay are about 450 envelopes, whose
 * refusals come back after all of them were handed over.
 * Tick-based rather than wall-clock, like Core's other retry bookkeeping,
 * so tests drive time by calling onTick().
 */
class RelayEnvelopeTracker
{
public:
  struct Entry
  {
    VNumber finalRecipientId = ID_INVALID; // only for an originated envelope: one to forward may name someone with no row
    QUuid finalRecipientUuid;
    VNumber nextHopId = ID_INVALID;
    VNumber previousHopId = ID_INVALID; // ID_INVALID when this node originated the envelope
    Message innerMessage;               // only for an originated envelope
    quint64 recordedAtTick = 0;

    /** @brief True if this node created the envelope, false if it only forwarded someone else's. */
    [[nodiscard]] bool originatedHere() const noexcept { return previousHopId == ID_INVALID; }
  };

  /**
   * @brief Constructs an empty tracker.
   * @param max_age_ticks Ticks after which an entry is forgotten.
   * @param max_entries Most entries kept at once; the oldest is evicted beyond that.
   */
  explicit RelayEnvelopeTracker( int max_age_ticks = 60, int max_entries = 1024 );

  RelayEnvelopeTracker( const RelayEnvelopeTracker& ) = delete;
  RelayEnvelopeTracker& operator=( const RelayEnvelopeTracker& ) = delete;
  RelayEnvelopeTracker( RelayEnvelopeTracker&& ) = delete;
  RelayEnvelopeTracker& operator=( RelayEnvelopeTracker&& ) = delete;

  /** @brief Remembers an envelope this node created for inner_message and handed to next_hop_id. A null envelope_id is ignored. */
  void recordOriginated( const QUuid& envelope_id, VNumber final_recipient_id, const QUuid& final_recipient_uuid, VNumber next_hop_id, const Message& inner_message );

  /** @brief Remembers an envelope this node received from previous_hop_id and forwarded to next_hop_id. A null envelope_id is ignored. */
  void recordForwarded( const QUuid& envelope_id, const QUuid& final_recipient_uuid, VNumber next_hop_id, VNumber previous_hop_id );

  /**
   * @brief Removes and returns the entry for envelope_id, but only if it was handed to refusing_hop_id.
   *
   * **Only the hop an envelope was actually given to may refuse it**: a
   * refusal from any other peer leaves the entry untouched and returns
   * nothing, so a confused or hostile peer can't make this node drop or
   * re-route traffic it never carried.
   */
  [[nodiscard]] std::optional<Entry> takeIfHandedTo( const QUuid& envelope_id, VNumber refusing_hop_id );

  /** @brief Changes the most entries kept at once (at least 1); a smaller value forgets the oldest at once. */
  void setMaxEntries( int max_entries );

  /** @brief Advances time by one tick, forgetting every entry older than the maximum age. */
  void onTick();

  /** @brief Number of entries currently remembered. */
  [[nodiscard]] int size() const noexcept;

private:
  void insert( const QUuid& envelope_id, Entry entry );

  QHash<QUuid, Entry> m_entries;
  QList<QUuid> m_insertionOrder;
  quint64 m_currentTick = 0;
  int m_maxAgeTicks;
  int m_maxEntries;
};

#endif // MM_RELAYENVELOPETRACKER_H
