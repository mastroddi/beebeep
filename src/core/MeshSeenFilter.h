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

#ifndef MM_MESHSEENFILTER_H
#define MM_MESHSEENFILTER_H

#include <QByteArray>
#include <QList>

/**
 * @class MeshSeenFilter
 * @brief The mesh's long memory of packets seen: two Bloom filters taking turns, a fixed size whatever the crowd.
 *
 * CompactMeshRouter keeps an exact set of the packets it has seen, bounded
 * in entries; this filter answers for the ones that set has let go, for at
 * least as long as a store can give a packet back (the window). A key goes
 * into the current filter; a key is "seen" when either filter holds it.
 * The current one becomes the previous one, and the previous one is
 * emptied, when the window has passed since the current one was started
 * -- so a key is remembered between one and two windows.
 *
 * **Deliberately a fixed capacity per filter**: past c_capacity keys the
 * filter turns at once, before its window ends. A filled Bloom filter
 * answers "seen" to everything, and one radio flooding fresh packets would
 * then make every node drop every fresh packet: an early turn trades that
 * blackout for a shorter memory, at worst a stored packet delivered again.
 * With c_bits bits, c_hashes hashes and c_capacity keys, the chance that a
 * fresh packet is taken for seen is under c_falsePositiveBound; the test
 * measures it with a radio flooding past the capacity.
 *
 * **Deliberately the seen key itself as the hash**: it is the first bytes
 * of SHA-256 over the envelope, uniform already; the c_hashes positions
 * come from its two 32-bit halves by double hashing.
 *
 * **Pure**: the caller passes the clock.
 */
class MeshSeenFilter
{
public:
  /** @brief The bits of each of the two filters: 16 KiB. */
  static constexpr int c_bits = 131072;

  /** @brief The bit positions set and tested per key. */
  static constexpr int c_hashes = 7;

  /** @brief The keys one filter takes before it turns early. */
  static constexpr int c_capacity = 4096;

  /** @brief One full filter's false-positive rate, (1 - e^(-c_hashes * c_capacity / c_bits))^c_hashes: about 1.1e-5; with both full, about twice. */
  static constexpr double c_falsePositiveBound = 1.2e-5;

  /** @brief Remembers for window_msecs at least. */
  explicit MeshSeenFilter( qint64 window_msecs = 0 );

  /** @brief A new window from the next turn on; the keys held stay. */
  void setWindowMsecs( qint64 window_msecs ) noexcept;

  /** @brief Remembers key (at least its first 8 bytes) from now on. */
  void insert( const QByteArray& key, qint64 now_msecs );

  /** @brief True for a key inserted within the window, or a false positive. */
  [[nodiscard]] bool contains( const QByteArray& key, qint64 now_msecs );

  /** @brief The keys in the current filter. */
  [[nodiscard]] int currentCount() const noexcept;

  /** @brief The turns made because a filter was full, before its window ended. */
  [[nodiscard]] quint64 earlyTurns() const noexcept;

private:
  void turnIfDue( qint64 now_msecs );
  void turn( qint64 now_msecs );
  [[nodiscard]] static bool test( const QList<quint64>& bits, const QByteArray& key );
  static void set( QList<quint64>& bits, const QByteArray& key );

  qint64 m_windowMsecs{ 0 };
  QList<quint64> m_current;
  QList<quint64> m_previous;
  int m_currentCount{ 0 };
  qint64 m_currentSinceMsecs{ -1 };
  quint64 m_earlyTurns{ 0 };
};

#endif // MM_MESHSEENFILTER_H
