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


#ifndef MM_SCREENSHARECANVAS_H
#define MM_SCREENSHARECANVAS_H

#include "ScreenShareCachedTile.h"
#include "ScreenShareFramePayload.h"

#include <QHash>
#include <QImage>
#include <QPoint>
#include <QString>

/**
 * @class ScreenShareCanvas
 * @brief The viewer's picture of the shared screen: a frame's parts applied to it, the tile cache, the pointer.
 *
 * Plain and single-threaded -- ScreenShareViewController runs it on a
 * worker thread. A part is applied whole or the canvas says it failed:
 * **a failure is never guessed around** -- an operation outside the
 * picture, an image that does not decode to its rect, a slot that is not
 * there -- the caller asks for a keyframe, and nothing it did is undone
 * (the keyframe repaints it all).
 *
 * **A copy honours overlap by row order** (a scroll down copies from the
 * bottom row up), never a QPainter self-blit. **The cache is the
 * sharer's to manage**: it names every slot within the viewer's cacheBytes,
 * so the canvas only stores and draws; if the sharer ever overfilled it,
 * the oldest tiles go first and a later CacheRef to one of them fails.
 */
class ScreenShareCanvas
{
public:
  explicit ScreenShareCanvas( qint64 cache_bytes );

  /**
   * @brief Applies one part: a keyframe's first part empties the cache and starts the picture again at the part's size.
   * @param part One part of a frame's operations, as decoded from the wire; a bad one is refused, never trusted.
   * @param error On failure, why (for the log and the counters).
   * @return False when the picture can no longer be trusted: the caller asks for a keyframe.
   */
  bool apply( const ScreenShareFramePayload& part, QString* error = nullptr );

  /** @brief The picture, Format_RGB32; null before the first keyframe. */
  [[nodiscard]] const QImage& image() const noexcept { return m_image; }
  /** @brief The pointer's position on the shared screen, (-1, -1) while it is elsewhere. */
  [[nodiscard]] QPoint cursorPosition() const noexcept { return m_cursor; }
  /** @brief The pointer's shape, Format_ARGB32; null until the sharer sent one. */
  [[nodiscard]] const QImage& cursorShape() const noexcept { return m_cursorShape; }
  [[nodiscard]] QPoint cursorHotSpot() const noexcept { return m_cursorHotSpot; }
  [[nodiscard]] int cachedTiles() const noexcept { return static_cast<int>( m_cache.size() ); }
  [[nodiscard]] qint64 cachedBytes() const noexcept { return m_cachedBytes; }
  /** @brief How many CacheRef operations drew a tile from the cache. */
  [[nodiscard]] quint64 cacheHits() const noexcept { return m_cacheHits; }
  /** @brief Operations applied, by kind (ScreenShareOperation::Kind's value). */
  [[nodiscard]] const QHash<int, quint64>& operationsApplied() const noexcept { return m_operationsApplied; }

private:
  bool applyOperation( const ScreenShareOperation& operation, QString* error );
  void store( qint32 slot, const QImage& tile );
  void draw( const QImage& tile, const QPoint& at );
  void fill( const QRect& rect, quint32 color );
  void copy( const QRect& source, const QPoint& destination );

  qint64 m_cacheBudget;
  QImage m_image;
  QHash<qint32, ScreenShareCachedTile> m_cache;
  qint64 m_cachedBytes = 0;
  quint64 m_storedCount = 0;
  quint64 m_cacheHits = 0;
  QPoint m_cursor{ -1, -1 };
  QImage m_cursorShape;
  QPoint m_cursorHotSpot;
  QHash<int, quint64> m_operationsApplied;
};

#endif // MM_SCREENSHARECANVAS_H
