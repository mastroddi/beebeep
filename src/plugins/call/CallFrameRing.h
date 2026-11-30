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

#ifndef MM_CALLFRAMERING_H
#define MM_CALLFRAMERING_H

#include "CallInboundFrame.h"

#include <atomic>
#include <thread>
#include <vector>

/**
 * @class CallFrameRing
 * @brief A bounded single-producer, single-consumer ring of frames: the live channel's thread pushes, the media thread drains.
 *
 * The far end's frames reach the call on the live channel's own thread
 * (CallMediaEngine is the channel's frame receiver); the jitter buffer is
 * the media thread's alone. Between them this ring, **lock-free**: no lock in
 * the audio path, no priority inversion between the two threads, and the
 * jitter buffer stays single-threaded. The media thread drains it at the
 * start of every playback pull, and each frame carries the socket's read
 * time, so a frame's wait here changes nothing in the statistics.
 *
 * **Deliberately single-producer**: every frame of every pair of every live
 * channel of the process is produced on the one live channel thread, so
 * even a group call's senders share one producer. A design that ever spread
 * channels over several threads would need a multi-producer ring here.
 * **Only that thread ever pushes**: a frame the channel handed to Core's
 * thread before the engine became its receiver is dropped there, never
 * pushed, so no second producer appears at the call's start. A Debug build
 * checks it: a push from a second thread asserts.
 *
 * **Full**: the newest frame is dropped and counted -- a media thread that
 * has not drained for capacity frames is not playing anyway.
 */
class CallFrameRing
{
public:
  /** @param capacity Frames held at most; rounded up to a power of two, at least 2. */
  explicit CallFrameRing( int capacity );

  /** @brief The producer's side: false (and counted) when the ring is full. */
  bool push( CallInboundFrame frame );

  /** @brief The consumer's side: the oldest frame into out; false when empty. */
  bool pop( CallInboundFrame& out );

  [[nodiscard]] int capacity() const noexcept { return static_cast<int>( m_slots.size() ); }
  /** @brief Frames dropped because the ring was full; read from any thread. */
  [[nodiscard]] quint64 dropped() const noexcept { return m_dropped.load( std::memory_order_relaxed ); }

private:
  std::vector<CallInboundFrame> m_slots;
  quint32 m_mask;
  std::atomic<quint32> m_head{ 0 };  /**< The next slot the producer writes; written by the producer only. */
  std::atomic<quint32> m_tail{ 0 };  /**< The next slot the consumer reads; written by the consumer only. */
  std::atomic<quint64> m_dropped{ 0 };
#ifndef QT_NO_DEBUG
  std::atomic<std::thread::id> m_producer{}; ///< The thread of the first push: every later push must come from it
#endif
};

#endif // MM_CALLFRAMERING_H
