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


#ifndef MM_SCREENSHAREDAMAGE_H
#define MM_SCREENSHAREDAMAGE_H

#include <QImage>
#include <QList>
#include <QRect>

/**
 * @class ScreenShareDamage
 * @brief The newest capture cut into tiles: each tile's content hash, kept from one capture to the next, and how often it changes.
 *
 * Shared by every viewer: what each one holds is compared with these
 * hashes (ScreenShareEncoder), never with the previous capture. **Compare
 * first, hash only what changed**: each tile's rows are
 * compared with the previous capture's, stopping at the first difference,
 * and only a tile that differs is hashed again -- reading every byte of
 * every tile to hash it was the cost at 4K. **The hash is seeded per
 * session** (a random 64-bit seed): only the sharer hashes, so it never has
 * to agree with another machine, and a page on the shared screen cannot
 * craft two tiles of one hash to show the viewer a wrong one.
 *
 * **Moving or still**: a tile that changed at least lossyFramesPerSecond
 * times within the last second is moving (JPEG at the moving quality, few
 * colours at the moving palette); any other is still.
 */
class ScreenShareDamage
{
public:
  ScreenShareDamage( int tile_size, quint64 seed );

  /** @brief Takes the newest capture (Format_RGB32); a first one or one of another size changes every tile. */
  void update( const QImage& frame, qint64 now_msecs );

  [[nodiscard]] const QImage& frame() const noexcept { return m_frame; }
  /** @brief The capture before the newest one (null before the second): what a viewer in step holds, for the scroll detection. */
  [[nodiscard]] const QImage& previousFrame() const noexcept { return m_previous; }
  /** @brief Tile index's hash in the previous capture: a viewer holding all of these is in step with it. */
  [[nodiscard]] quint64 previousTileHash( int index ) const { return m_previousHashes.at( index ); }
  /** @brief The smallest rect holding every tile the last update found changed; empty when none did, or on a new size. */
  [[nodiscard]] QRect changedArea() const noexcept { return m_changedArea; }
  /** @brief Grows at every update: what a result computed from one capture is remembered by. */
  [[nodiscard]] quint64 generation() const noexcept { return m_generation; }
  [[nodiscard]] int tileCount() const noexcept { return static_cast<int>( m_hashes.size() ); }
  [[nodiscard]] int columns() const noexcept { return m_columns; }
  [[nodiscard]] int rows() const noexcept { return m_rows; }
  [[nodiscard]] QRect tileRect( int index ) const;
  [[nodiscard]] quint64 tileHash( int index ) const { return m_hashes.at( index ); }
  /** @brief True when tile index changed at least changes_per_second times within the second before now. */
  [[nodiscard]] bool isMoving( int index, qint64 now_msecs, int changes_per_second ) const;
  /** @brief How many tiles the last update found changed: what a scenario reads to see the screen move. */
  [[nodiscard]] int lastChangedTiles() const noexcept { return m_lastChangedTiles; }

private:
  [[nodiscard]] quint64 hashOf( const QRect& rect ) const;
  [[nodiscard]] bool sameAsPrevious( const QImage& frame, const QRect& rect ) const;

  int m_tileSize;
  quint64 m_seed;
  QImage m_frame;
  QImage m_previous;
  QList<quint64> m_previousHashes;
  QRect m_changedArea;
  quint64 m_generation = 0;
  int m_columns = 0;
  int m_rows = 0;
  QList<quint64> m_hashes;
  QList<QList<qint64>> m_changes; ///< Per tile, its most recent change times, the oldest first; never longer than the heat window needs.
  int m_lastChangedTiles = 0;
};

#endif // MM_SCREENSHAREDAMAGE_H
