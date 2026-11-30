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


#ifndef MM_LIVECHANNELREPLAYWINDOW_H
#define MM_LIVECHANNELREPLAYWINDOW_H

#include <QBitArray>

/**
 * @class LiveChannelReplayWindow
 * @brief The anti-replay window of one stream from one peer: the highest sequence accepted and which of the last N below it were.
 *
 * IPsec's window. **Asked and moved only after a datagram opened**
 * (LiveChannelReceiveKey): a forged datagram never reaches it, so it
 * can never slide the window or burn a sequence. Newer than the highest:
 * accepted, the window slides; below it and inside the window, not seen:
 * accepted out of order (delivered at once, no reordering buffer); seen:
 * a duplicate or a replay -- the same frame reaching us by UDP and by the
 * TCP fallback during a switch included, since the window is per stream,
 * not per path; older than the window: late, dropped. **Bounded by its
 * size**: one bit per sequence of the window, whatever the peer sends.
 */
class LiveChannelReplayWindow
{
public:
  /** @brief What a sequence is worth to this window. */
  enum class Verdict : quint8
  {
    New,        /**< Above the highest accepted: the stream moves on. */
    OutOfOrder, /**< Below the highest, inside the window, not seen: late by a little, still delivered. */
    Duplicate,  /**< Inside the window and already accepted: a replay, or the same frame by the other path. */
    Late        /**< Older than the window (or 0): too old to tell a replay from a straggler. */
  };

  /** @param size How many sequences below the highest are remembered ([Plugins] liveChannelReplayWindow); at least 1. */
  explicit LiveChannelReplayWindow( int size );

  /** @brief What sequence would be, without moving anything. */
  [[nodiscard]] Verdict check( quint32 sequence ) const;

  /** @brief Checks sequence and, when New or OutOfOrder, records it. @return The verdict. */
  Verdict accept( quint32 sequence );

  [[nodiscard]] inline quint32 highest() const noexcept { return m_highest; }
  [[nodiscard]] inline quint64 accepted() const noexcept { return m_accepted; }

  /** @brief The frames never seen between the first accepted and the highest: RTP's cumulative loss, never negative. */
  [[nodiscard]] quint64 lost() const noexcept;

private:
  [[nodiscard]] inline qsizetype slotOf( quint32 sequence ) const noexcept { return static_cast<qsizetype>( sequence % static_cast<quint32>( m_seen.size() ) ); }

  QBitArray m_seen;       /**< One bit per sequence of the window, indexed by sequence modulo the size. */
  quint32 m_highest{ 0 }; /**< 0 before the first: every real sequence starts at 1. */
  quint32 m_first{ 0 };   /**< The first sequence accepted, the base of lost(). */
  quint64 m_accepted{ 0 };
};

#endif // MM_LIVECHANNELREPLAYWINDOW_H
