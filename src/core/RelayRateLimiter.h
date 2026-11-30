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

#ifndef MM_RELAYRATELIMITER_H
#define MM_RELAYRATELIMITER_H

#include <QHash>
#include <QUuid>

/**
 * @class RelayRateLimiter
 * @brief Per-origin token buckets a relay hop spends before forwarding an envelope.
 *
 * Two buckets per origin uuid, both of which must cover an envelope: one
 * counting envelopes, one counting bytes. Each starts full (the burst),
 * loses one envelope and the envelope's size per forward, and is refilled by
 * a fixed amount every tick, never past the burst. A relay cannot read
 * E2E-encrypted content, but without this it could still be used to flood
 * the next hop.
 *
 * **Bounded memory**: an origin whose buckets are full again is forgotten
 * on the next tick -- it would start full anyway -- and at most a fixed
 * number of origins are tracked; an envelope from a new origin while the
 * table is full is refused until older ones refill. **The origin is only
 * what the envelope declares**: a peer that forges a fresh origin per
 * envelope escapes the per-origin budget but fills the table, after which
 * every new origin is refused -- degraded, not open.
 *
 * Tick-based rather than wall-clock, like RelayEnvelopeTracker, so tests
 * drive time by calling onTick().
 */
class RelayRateLimiter
{
public:
  /**
   * @brief Constructs a limiter with no origin tracked yet.
   * @param envelopes_per_tick Envelopes added back to every bucket each tick.
   * @param envelope_burst Most envelopes a bucket holds, and what a new origin starts with.
   * @param bytes_per_tick Bytes added back to every bucket each tick.
   * @param byte_burst Most bytes a bucket holds, and what a new origin starts with.
   * @param max_origins Most origins tracked at once.
   */
  explicit RelayRateLimiter( int envelopes_per_tick = 20, int envelope_burst = 40,
                             qint64 bytes_per_tick = 1024 * 1024, qint64 byte_burst = 4 * 1024 * 1024,
                             int max_origins = 1024 );

  RelayRateLimiter( const RelayRateLimiter& ) = delete;
  RelayRateLimiter& operator=( const RelayRateLimiter& ) = delete;
  RelayRateLimiter( RelayRateLimiter&& ) = delete;
  RelayRateLimiter& operator=( RelayRateLimiter&& ) = delete;

  /**
   * @brief Spends one envelope of envelope_bytes from origin_uuid's buckets, if both can cover it.
   * @return True if the envelope may be forwarded; false if it must be refused, in which case nothing is spent.
   */
  [[nodiscard]] bool tryConsume( const QUuid& origin_uuid, qint64 envelope_bytes );

  /** @brief Whether tryConsume() would take this envelope now; spends nothing -- for a caller that must check two limiters before spending in either. */
  [[nodiscard]] bool canConsume( const QUuid& origin_uuid, qint64 envelope_bytes ) const;

  /** @brief Takes new numbers (a parameter changed); buckets already tracked are clamped to the new bursts. */
  void setLimits( int envelopes_per_tick, int envelope_burst, qint64 bytes_per_tick, qint64 byte_burst );

  /** @brief Refills every bucket by one tick's worth and forgets origins that are full again. */
  void onTick();

  /** @brief How many origins currently have a partly spent bucket. */
  [[nodiscard]] int trackedOrigins() const noexcept;

private:
  struct Buckets
  {
    int envelopes = 0;
    qint64 bytes = 0;
  };

  QHash<QUuid, Buckets> m_buckets;
  int m_envelopesPerTick;
  int m_envelopeBurst;
  qint64 m_bytesPerTick;
  qint64 m_byteBurst;
  int m_maxOrigins;
};

#endif // MM_RELAYRATELIMITER_H
