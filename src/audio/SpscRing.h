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

#ifndef MM_SPSCRING_H
#define MM_SPSCRING_H

#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <span>
#include <type_traits>
#include <vector>

/**
 * @class SpscRing
 * @brief A bounded single-producer, single-consumer ring of plain values, copied in and out in runs: lock-free.
 *
 * The playout's two threads meet here: the call's media thread writes the
 * PCM it decoded on its steady tick, and the sound device's thread (or the
 * synthetic speaker's timer) reads what it pulls; the device's pull records
 * go the other way in a second ring. **Lock-free**: no lock between a
 * device's real-time callback and the media thread, no priority inversion.
 *
 * Two counters that only grow -- what was ever written, what was ever read
 * -- each written by its own side only: the producer publishes a run with a
 * release store after copying it, the consumer acquires before copying out.
 * The capacity is exact, not a power of two (a 400 ms ring is 19200
 * samples): the index is the counter modulo the capacity.
 *
 * **Full or short**: write() takes what fits and says how much, read()
 * gives what there is and says how much -- what to do about the rest (a
 * tick skipped, silence played) is the caller's decision.
 */
template <typename T>
class SpscRing
{
  static_assert( std::is_trivially_copyable_v<T>, "SpscRing copies its values as bytes" );

public:
  /** @param capacity Values held at most, at least 1. */
  explicit SpscRing( size_t capacity )
   : m_slots( std::max<size_t>( capacity, 1 ) )
  {
  }

  SpscRing( const SpscRing& ) = delete;
  SpscRing& operator=( const SpscRing& ) = delete;
  SpscRing( SpscRing&& ) = delete;
  SpscRing& operator=( SpscRing&& ) = delete;

  [[nodiscard]] size_t capacity() const noexcept { return m_slots.size(); }

  /** @brief The values held now: exact on either side for its own use, a moment old for the other. */
  [[nodiscard]] size_t available() const noexcept
  {
    return static_cast<size_t>( m_written.load( std::memory_order_acquire ) - m_read.load( std::memory_order_acquire ) );
  }

  /** @brief The producer's side: copies as many of values as fit, oldest first; returns how many. */
  size_t write( std::span<const T> values ) noexcept
  {
    const quint64 written = m_written.load( std::memory_order_relaxed );
    const quint64 read = m_read.load( std::memory_order_acquire ); // the consumer is done with every slot before it
    const size_t room = capacity() - static_cast<size_t>( written - read );
    const size_t count = std::min( room, values.size() );
    copyIn( values.data(), count, static_cast<size_t>( written % capacity() ) );
    m_written.store( written + count, std::memory_order_release ); // the values before the counter that publishes them
    return count;
  }

  /** @brief The consumer's side: copies the oldest values held into out, as many as there are; returns how many (the rest of out untouched). */
  size_t read( std::span<T> out ) noexcept
  {
    const quint64 read = m_read.load( std::memory_order_relaxed );
    const quint64 written = m_written.load( std::memory_order_acquire );
    const size_t count = std::min( static_cast<size_t>( written - read ), out.size() );
    copyOut( out.data(), count, static_cast<size_t>( read % capacity() ) );
    m_read.store( read + count, std::memory_order_release ); // the slots are free once copied out
    return count;
  }

private:
  /** @brief Copies count values into the slots from index, in at most two runs: to the end of the slots, then from their start. */
  void copyIn( const T* values, size_t count, size_t index ) noexcept
  {
    const size_t first = std::min( count, capacity() - index );
    std::copy_n( values, first, m_slots.begin() + static_cast<std::ptrdiff_t>( index ) );
    std::copy_n( values + first, count - first, m_slots.begin() );
  }

  /** @brief Copies count values out of the slots from index, in at most two runs. */
  void copyOut( T* out, size_t count, size_t index ) const noexcept
  {
    const size_t first = std::min( count, capacity() - index );
    std::copy_n( m_slots.begin() + static_cast<std::ptrdiff_t>( index ), first, out );
    std::copy_n( m_slots.begin(), count - first, out + first );
  }

  std::vector<T> m_slots;
  std::atomic<quint64> m_written{ 0 }; ///< Values ever written; stored by the producer only
  std::atomic<quint64> m_read{ 0 };    ///< Values ever read; stored by the consumer only
};

#endif // MM_SPSCRING_H
