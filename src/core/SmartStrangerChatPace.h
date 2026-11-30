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


#ifndef MM_SMARTSTRANGERCHATPACE_H
#define MM_SMARTSTRANGERCHATPACE_H

#include "CoreTypes.h"
#include "StrangerChatConfig.h"

#include <QHash>

#include <functional>

/**
 * @class SmartStrangerChatPace
 * @brief Decides whether someone who is not a contact may put one more thing in a private chat: two token buckets per sender.
 *
 * **Two buckets, one per kind**, both sized `paceBurst` and refilled at
 * `pacePerMinute`:
 * - **Acked**: a message, an edit, a deletion, a poll's vote or closing.
 *   Each is acknowledged and owed by its sender until then, so one
 *   dropped over the pace is sent again later: delayed, never lost.
 * - **BestEffort**: typing, a reaction, a read and a read request. None is
 *   retried; over the pace it is simply dropped.
 *
 * **Deliberately two, not one**: a stranger's typing refreshes, several a
 * minute while writing, must never spend the tokens its messages need --
 * with one bucket, a long message typed by a non-contact would be dropped
 * and retried for nothing.
 *
 * **Bounded memory**, as SmartDefaultChatPace: a sender whose bucket is
 * full again is forgotten whenever a sender not kept arrives, and at most
 * `c_maxSenders` are kept per kind -- a new sender while every kept one
 * is still spending is refused until one refills: degraded, never open.
 *
 * **The monotonic clock is injected**, never the wall clock. The class
 * decides and never acts.
 */
class SmartStrangerChatPace
{
public:
  /** Milliseconds on a monotonic clock -- QElapsedTimer in production, a counter in tests. */
  using MonotonicClock = std::function<qint64()>;

  /** @brief Which of a sender's two buckets a thing spends from. */
  enum class Kind
  {
    Acked,     /**< Acknowledged and retried by its sender: a message, an edit, a deletion, a poll's vote or closing. */
    BestEffort /**< Never retried: typing, a reaction, a read, a read request. */
  };

  /** At most this many senders are kept per kind: a bound, not a tuning number. */
  static constexpr int c_maxSenders = 1024;

  /**
   * @brief Builds the decision with nobody seen yet.
   * @param config The rate and the burst.
   * @param monotonic_msecs The clock every instant is read from.
   */
  SmartStrangerChatPace( const StrangerChatConfig& config, MonotonicClock monotonic_msecs );

  SmartStrangerChatPace( const SmartStrangerChatPace& ) = delete;
  SmartStrangerChatPace& operator=( const SmartStrangerChatPace& ) = delete;
  SmartStrangerChatPace( SmartStrangerChatPace&& ) = delete;
  SmartStrangerChatPace& operator=( SmartStrangerChatPace&& ) = delete;

  /** @brief Replaces the numbers; every bucket is judged against them from its next use. */
  void setConfig( const StrangerChatConfig& config ) noexcept;

  /**
   * @brief Spends one of sender_id's kind, if its bucket holds one.
   * @return True if it may be taken; false if it is over the pace, in which case nothing is spent.
   */
  [[nodiscard]] bool trySpend( VNumber sender_id, Kind kind );

  /** @brief Gives back one Acked spent on something that turned out not to be new: a message already stored, sent again. */
  void refund( VNumber sender_id );

  /** @brief How many senders of kind are kept right now -- exposed for the bound's own test. */
  [[nodiscard]] int trackedSenders( Kind kind ) const noexcept;

private:
  /**
   * @struct Bucket
   * @brief One sender's tokens of one kind, and the instant from which the next one is counted.
   */
  struct Bucket
  {
    int tokens;
    qint64 countedFrom;
  };

  /** @brief The table of kind. */
  [[nodiscard]] QHash<VNumber, Bucket>& bucketsOf( Kind kind ) noexcept;

  /** @brief Milliseconds between two tokens earned. */
  [[nodiscard]] qint64 intervalMsecs() const noexcept;

  /** @brief Adds the tokens earned since bucket.countedFrom, never past the burst; true if the bucket is full. */
  bool refill( Bucket& bucket, qint64 now_msecs ) const noexcept;

  /** @brief Forgets every sender of buckets whose bucket is full again. */
  void forgetFullSenders( QHash<VNumber, Bucket>& buckets, qint64 now_msecs );

  StrangerChatConfig m_config;
  MonotonicClock m_now;
  QHash<VNumber, Bucket> m_acked;      /**< Bounded as the class comment says. */
  QHash<VNumber, Bucket> m_bestEffort; /**< Bounded as the class comment says. */
};

#endif // MM_SMARTSTRANGERCHATPACE_H
