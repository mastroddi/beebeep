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

#ifndef MM_RELAYENVELOPEDEDUPLICATOR_H
#define MM_RELAYENVELOPEDEDUPLICATOR_H

#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @class RelayEnvelopeDeduplicator
 * @brief Short-lived memory of the relay envelopes this node recently received, so the same envelope arriving twice is handled once.
 *
 * Every envelope carries a random envelopeId, and a re-route or an ack retry
 * always wraps the message in a fresh one: the same id arriving again is a
 * copy of something already delivered or forwarded (resent over a second
 * link to the same peer, or looping back), never a new attempt.
 *
 * **Bounded on purpose, like RelayEnvelopeTracker**: an id is forgotten after
 * a fixed number of ticks, and at most a fixed number are kept, oldest
 * evicted first. Forgetting one only means a very late copy is handled
 * again: the hop count still ends any loop and the receiver still
 * deduplicates chat messages by uuid.
 */
class RelayEnvelopeDeduplicator
{
public:
  /**
   * @brief Constructs an empty deduplicator.
   * @param max_age_ticks Ticks after which an id is forgotten.
   * @param max_entries Most ids kept at once; the oldest is evicted beyond that.
   */
  explicit RelayEnvelopeDeduplicator( int max_age_ticks = 60, int max_entries = 1024 );

  RelayEnvelopeDeduplicator( const RelayEnvelopeDeduplicator& ) = delete;
  RelayEnvelopeDeduplicator& operator=( const RelayEnvelopeDeduplicator& ) = delete;
  RelayEnvelopeDeduplicator( RelayEnvelopeDeduplicator&& ) = delete;
  RelayEnvelopeDeduplicator& operator=( RelayEnvelopeDeduplicator&& ) = delete;

  /**
   * @brief Records envelope_id and reports whether this is the first time it was seen.
   *
   * A null envelope_id is never recorded and always counts as new: there is
   * nothing to match a copy against. None reaches here from the wire:
   * RelayEnvelopePayload::fromByteArray() refuses it.
   * @return True if envelope_id was not remembered yet, false for a copy.
   */
  [[nodiscard]] bool recordIfNew( const QUuid& envelope_id );

  /** @brief Advances time by one tick, forgetting every id older than the maximum age. */
  void onTick();

  /** @brief Number of ids currently remembered. */
  [[nodiscard]] int size() const noexcept;

private:
  QHash<QUuid, quint64> m_recordedAtTick;
  QList<QUuid> m_insertionOrder;
  quint64 m_currentTick = 0;
  int m_maxAgeTicks;
  int m_maxEntries;
};

#endif // MM_RELAYENVELOPEDEDUPLICATOR_H
