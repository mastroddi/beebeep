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


#ifndef MM_SMARTDEFAULTCHATPACE_H
#define MM_SMARTDEFAULTCHATPACE_H

#include "CoreTypes.h"
#include "DefaultChatConfig.h"

#include <QHash>

#include <functional>

/**
 * @class SmartDefaultChatPace
 * @brief Decides whether one sender may put one more message in the room of whoever is online now: a token bucket per sender.
 *
 * Each sender's bucket starts full with `paceBurst` tokens, a message
 * spends one, and one comes back every `paceIntervalMsecs`, never past
 * the burst -- on average one message every two seconds, with room for
 * the jitter of an honest sender. Core asks it on both sides: for its own
 * sends under ID_LOCAL_USER (refused past it, with the reason), and for
 * every message arriving in the room (dropped past it, unacknowledged).
 * The class decides and never acts.
 *
 * **A writer on BeeBEEP 5 has numbers of its own**, `legacyPaceBurst`
 * and `legacyPaceIntervalMsecs` (six back to back, then one a second):
 * its composer has no pause and cannot be changed, so a quick exchange of
 * short lines must pass, while a flood is still held. Core says which
 * kind each sender is; a bucket is judged by the numbers of the kind its
 * sender was at its last message.
 *
 * **Bounded memory**: a sender whose bucket is full again is forgotten --
 * it would start full anyway -- whenever a sender not kept arrives, and
 * at most `c_maxSenders` are kept: a new sender while every kept one is
 * still spending is refused until one refills -- degraded, never open. The room is capped at 100
 * people, so the bound is reached only by a sender forging identities.
 *
 * **The monotonic clock is injected**, never the wall clock: a pace must
 * not change when somebody sets the system time.
 */
class SmartDefaultChatPace
{
public:
  /** Milliseconds on a monotonic clock -- QElapsedTimer in production, a counter in tests. */
  using MonotonicClock = std::function<qint64()>;

  /** At most this many senders are kept: a bound, not a tuning number. */
  static constexpr int c_maxSenders = 256;

  /**
   * @brief Builds the decision with nobody seen yet.
   * @param config The burst and the interval.
   * @param monotonic_msecs The clock every instant is read from.
   */
  SmartDefaultChatPace( const DefaultChatConfig& config, MonotonicClock monotonic_msecs );

  SmartDefaultChatPace( const SmartDefaultChatPace& ) = delete;
  SmartDefaultChatPace& operator=( const SmartDefaultChatPace& ) = delete;
  SmartDefaultChatPace( SmartDefaultChatPace&& ) = delete;
  SmartDefaultChatPace& operator=( SmartDefaultChatPace&& ) = delete;

  /** @brief Replaces the numbers; every bucket is judged against them from its next use. */
  void setConfig( const DefaultChatConfig& config ) noexcept;

  /**
   * @brief Spends one message of sender_id's bucket, if it holds one.
   * @param sender_id The writer: a peer's id, or ID_LOCAL_USER for our own sends.
   * @param is_legacy True for a writer on BeeBEEP 5, judged by the legacy numbers; a bucket already kept takes the new kind from this message on.
   * @return True if the message may go (or be taken); false if it is over the pace, in which case nothing is spent.
   */
  [[nodiscard]] bool trySpend( VNumber sender_id, bool is_legacy = false );

  /**
   * @brief Gives back one message spent on something that turned out not to be new: a sender's retry of a message already held.
   * @param sender_id The writer charged for it.
   */
  void refund( VNumber sender_id );

  /** @brief How many senders are kept right now -- exposed for the bound's own test. */
  [[nodiscard]] inline int trackedSenders() const noexcept;

private:
  /**
   * @struct Bucket
   * @brief One sender's tokens, and the instant from which the next one is counted.
   */
  struct Bucket
  {
    int tokens;
    qint64 countedFrom;
    bool isLegacy;
  };

  /** @brief The burst bucket is judged by: the legacy one for a writer on BeeBEEP 5. */
  [[nodiscard]] int burstOf( const Bucket& bucket ) const noexcept;

  /** @brief Adds the tokens earned since bucket.countedFrom, never past the burst; true if the bucket is full. */
  bool refill( Bucket& bucket, qint64 now_msecs ) const noexcept;

  /** @brief Forgets every sender whose bucket is full again. */
  void forgetFullSenders( qint64 now_msecs );

  DefaultChatConfig m_config;
  MonotonicClock m_now;
  QHash<VNumber, Bucket> m_buckets;
};

inline int SmartDefaultChatPace::trackedSenders() const noexcept { return static_cast<int>( m_buckets.size() ); }

#endif // MM_SMARTDEFAULTCHATPACE_H
