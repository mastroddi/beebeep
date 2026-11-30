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


#ifndef MM_RELAYENVELOPEHOLD_H
#define MM_RELAYENVELOPEHOLD_H

#include "CoreTypes.h"
#include "Message.h"

#include <QHash>
#include <QList>
#include <QUuid>

/**
 * @class RelayEnvelopeHold
 * @brief The Relay envelopes addressed here that arrived before their origin's E2E key: held, still sealed, until the key is pinned.
 *
 * **Why it exists**: the two ends of a relayed exchange learn each
 * other's key at different moments -- the sender may hold the
 * recipient's key, and seal to it, a few hundred milliseconds before the
 * recipient holds the sender's. An envelope arriving in that window
 * cannot be opened; dropped, its message waited for the sender's ack
 * retry, 30 s later. Held here instead, it is opened the moment the key
 * is pinned.
 *
 * **Only holds, decides nothing** (no Smart): Core says what to hold, when
 * an origin's key arrived and when time passed. What is held is the Relay
 * message **as received** -- nothing decrypted, nothing trusted before the
 * open. Bounded five ways, every number the caller's (`[Scaling]`
 * relayHeldEnvelope*): in total, per origin, per delivering neighbour, in
 * bytes, and in time; what a bound or the time pushes out is dropped.
 * **The neighbour and the bytes are deliberately bounds of their own**:
 * an origin is whatever uuid the envelope claims, so one neighbour sending
 * under fresh random origins passes the per-origin bound -- it would fill
 * the hold, push out the genuine entries and pin up to the total of
 * frame-sized envelopes. **And a neighbour makes room only from its own
 * entries**: at its own count and bytes, the total, the bytes or an
 * origin's bound it gives up its own oldest, and with none to give the new
 * envelope is not held; two frame-sized envelopes, or junk under a genuine
 * origin's uuid, never push out what other neighbours delivered. Safe
 * only because a neighbour's own bounds sit below the total's (the
 * caller's defaults: 8 of 32, 4 of 16 MiB): no single neighbour reaches
 * the total, so none can keep the others out.
 */
class RelayEnvelopeHold
{
public:
  /** @brief One held envelope: the link it came by, the Relay message as received, when it was held. */
  struct Entry
  {
    VNumber viaUserId{ ID_INVALID };
    Message message;
    qint64 heldAtMsecs{ 0 };
  };

  /** @brief The bounds of one hold() call, the caller's numbers; any of them zero holds nothing. */
  struct Limits
  {
    int maxTotal{ 0 };        /**< At most this many held in all: the delivering neighbour's own oldest go to make room; with none of its own, the new one is not held. */
    int maxPerOrigin{ 0 };    /**< At most this many for one origin: that origin's oldest the same neighbour delivered goes; with none, the new one is not held. */
    int maxPerNeighbour{ 0 }; /**< At most this many delivered by one neighbour: that neighbour's oldest goes. */
    qint64 maxBytes{ 0 };     /**< At most this many Relay payload bytes held in all, made room for as maxTotal is; a larger envelope alone is not held. */
    qint64 maxBytesPerNeighbour{ 0 }; /**< At most this many bytes delivered by one neighbour: that neighbour's oldest go; a larger envelope alone is not held. */
  };

  RelayEnvelopeHold() = default;

  RelayEnvelopeHold( const RelayEnvelopeHold& ) = delete;
  RelayEnvelopeHold& operator=( const RelayEnvelopeHold& ) = delete;
  RelayEnvelopeHold( RelayEnvelopeHold&& ) = delete;
  RelayEnvelopeHold& operator=( RelayEnvelopeHold&& ) = delete;

  /**
   * @brief Holds message for origin_uuid, after its origin's other held envelopes.
   * @param origin_uuid The uuid the envelope names as its origin, whose E2E key is awaited; the per-origin bound counts these.
   *        **Deliberately the uuid, not a user id**: an origin nobody here knows gets no user row for an envelope that has not opened.
   * @param via_user_id The user whose link delivered it, kept with the entry so it is opened as received from there.
   * @param message The Relay message exactly as received.
   * @param now_msecs Monotonic milliseconds the envelope's age counts from: now, or when it was first held for one held again.
   * @param limits The bounds, see Limits.
   * @param dropped_out Set to how many held envelopes were dropped to make room.
   * @return False, holding nothing, when a bound is zero (holding is off), the envelope alone is over maxBytes, or room could only be made from other neighbours' envelopes: it goes as it always went.
   */
  bool hold( const QUuid& origin_uuid, VNumber via_user_id, const Message& message, qint64 now_msecs, const Limits& limits, int* dropped_out );

  /** @brief Every envelope held for origin_uuid, in arrival order, no longer held. */
  [[nodiscard]] QList<Entry> take( const QUuid& origin_uuid );

  /** @brief Drops what was held longer than hold_msecs; how many. */
  int expire( qint64 now_msecs, qint64 hold_msecs );

  /** @brief How many are held now. */
  [[nodiscard]] int size() const noexcept { return m_size; }

  /** @brief How many are held for origin_uuid now. */
  [[nodiscard]] int sizeFor( const QUuid& origin_uuid ) const { return static_cast<int>( m_byOrigin.value( origin_uuid ).size() ); }

  /** @brief How many held now came by via_user_id's link. */
  [[nodiscard]] int sizeVia( VNumber via_user_id ) const;

  /** @brief The Relay payload bytes held now that via_user_id's link delivered. */
  [[nodiscard]] qint64 bytesVia( VNumber via_user_id ) const;

  /** @brief The Relay payload bytes held now. */
  [[nodiscard]] qint64 bytes() const noexcept { return m_bytes; }

private:
  /** @brief Drops the oldest envelope held for any origin, or only among those via_user_id delivered when it is valid. */
  void dropOldest( VNumber via_user_id = ID_INVALID );

  /** @brief Drops origin_uuid's oldest envelope that via_user_id delivered; false when it delivered none of them. */
  bool dropOldestOf( const QUuid& origin_uuid, VNumber via_user_id );
  /** @brief The bytes one entry counts for. */
  [[nodiscard]] static qint64 bytesOf( const Entry& entry ) noexcept { return entry.message.data().size(); }

  QHash<QUuid, QList<Entry>> m_byOrigin; /**< Per origin, arrival order; bounded by the caller's limits. */
  int m_size{ 0 };
  qint64 m_bytes{ 0 };
};

#endif // MM_RELAYENVELOPEHOLD_H
