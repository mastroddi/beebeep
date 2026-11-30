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


#ifndef MM_SCREENSHAREENCODER_H
#define MM_SCREENSHAREENCODER_H

#include "ScreenShareConfig.h"
#include "ScreenShareDamage.h"
#include "ScreenShareEncodedFrame.h"
#include "ScreenShareTileChoice.h"
#include "ScreenShareVideoDetector.h"
#include "ScreenShareViewerTiles.h"

#include <QHash>
#include <QImage>
#include <QList>
#include <QPair>
#include <QThreadPool>
#include <QUuid>
#include <QVariantMap>

#include <functional>

/**
 * @class ScreenShareEncoder
 * @brief The sharer's encoder v1: from the newest capture and what one viewer holds, the operations that bring that viewer to it.
 *
 * Plain and single-threaded -- ScreenShareEncodeWorker runs it beside the
 * capture, off Core's thread. What it does, and what the remote-desktop
 * products it learned from taught:
 *
 * * **Damage per viewer**: a viewer is sent the tiles whose hash
 *   differs from what it holds, taken from the newest capture -- never "the
 *   changes since the previous frame": a viewer paced down misses no change
 *   and is sent nothing twice, and a tile that went A, B, A while it waited
 *   costs nothing.
 * * **Encode once, send to many** (the encode memo): every encoded tile is
 *   kept by (hash, codec, quality) within encodeMemoBytes, so viewers in step
 *   share the bytes and a late viewer's keyframe costs no new encoding.
 * * **Classified per tile** (ScreenShareTileClassifier): solid tiles become
 *   fills here, merged into rectangles of one colour (a blank page is one
 *   operation); every other tile goes lossless first -- the indexed format
 *   up to 256 colours, WebP lossless to a viewer that reads it -- and lossy
 *   only where exactness weighs too much (a photograph, a film).
 * * **Encoded on several threads**: the tiles a frame has to encode are
 *   classified on up to encodeThreads threads (the machine's cores by
 *   default), each taking the next tile until none is left; the memo, the
 *   cache slots and the counters are updated after, on this thread, in the
 *   frame's order. WebP costs 0.2 to 2 ms a tile, so a film's frame of
 *   some 270 changed tiles is too much for one thread at 15 frames a second.
 * * **A scroll as one Copy**: to a viewer in step with the previous
 *   capture -- the hashes it holds are that capture's, so its picture is
 *   it --, a band the newest capture shows moved up or down
 *   (ScreenShareScrollDetector) goes as a Copy the viewer applies to its
 *   own picture, and only the tiles where that picture then differs from
 *   the newest capture are sent. A viewer behind gets the tiles as before.
 * * **A film found by itself**: at each capture the tiles moving at every
 *   capture, those a scroll brings left out, feed a
 *   ScreenShareVideoDetector; while it says film -- or "Optimize for video"
 *   is on -- the moving tiles of many colours skip the lossless trial, and
 *   the session raises its frame rate (isVideoFound(), in the stats).
 * * **The refresh on spare capacity**: when a viewer has no
 *   fresh damage, up to refreshTilesPerFrame of its lossy tiles unchanged for
 *   refreshDelayMsecs are sent again at the still class -- lossless, to a
 *   viewer that reads WebP --, in random order (an area is not spoiled and
 *   restored in turn).
 * * **The cache** (cacheEnabled, on by default): per viewer a slot per tile
 *   within its cacheBytes, least recently used overwritten; a tile it holds
 *   in a slot goes as a CacheRef, and a reference to a lossy slot makes the
 *   tile lossy again.
 * * **The pointer apart**: its position in every frame's header,
 *   its shape once per change.
 */
class ScreenShareEncoder
{
public:
  ScreenShareEncoder( const ScreenShareConfig& config, quint64 seed );

  /** @brief The newest capture, already scaled to the stream's size; the film detection counts its moving tiles. */
  void setFrame( const QImage& frame, qint64 now_msecs );
  /** @brief "Optimize for video": every moving tile of many colours lossy, whatever the detection says. */
  void setOptimizeForVideo( bool on ) noexcept { m_optimizeForVideo = on; }
  /** @brief The detection says the share shows a film: what raises the session's frame rate by itself. */
  [[nodiscard]] bool isVideoFound() const noexcept { return m_video.isVideo(); }
  /** @brief The film detection from empty (ScreenShareVideoDetector::reset()): what a pause does. */
  void resetVideoDetection() noexcept { m_video.reset(); }
  /** @brief The film's way of encoding is on: found, or asked for. */
  [[nodiscard]] bool isVideo() const noexcept { return m_optimizeForVideo || m_video.isVideo(); }
  /** @brief The pointer: its position in the stream's pixels ((-1, -1) when away) and its shape with the serial that names it. */
  void setCursor( const QPoint& position, const QImage& shape, const QPoint& hot_spot, quint64 serial );

  void addViewer( const QUuid& viewer, quint32 codecs, quint32 cache_bytes );
  void removeViewer( const QUuid& viewer );
  [[nodiscard]] bool hasViewer( const QUuid& viewer ) const { return m_viewers.contains( viewer ); }

  /**
   * @brief The frame that brings viewer to the newest capture: every tile on a keyframe (its cache emptied), else what differs, else a refresh.
   * @return Empty when nothing is to be sent; a keyframe whatever happens when keyframe is true or the size changed.
   */
  [[nodiscard]] ScreenShareEncodedFrame encodeFor( const QUuid& viewer, bool keyframe, qint64 now_msecs );

  [[nodiscard]] QSize size() const { return m_damage.frame().size(); }
  [[nodiscard]] const ScreenShareDamage& damage() const noexcept { return m_damage; }
  /** @brief The counters a scenario reads: tiles by class, bytes by codec, memo hits, refreshes, cache references. */
  [[nodiscard]] QVariantMap stats() const;

private:
  /** @brief True when viewer holds exactly the previous capture: what a Copy may be applied to. */
  [[nodiscard]] bool isInStep( const ScreenShareViewerTiles& tiles ) const;
  /** @brief The newest capture's scroll against the previous one, found once per capture whoever asks. */
  [[nodiscard]] bool hasScroll();
  /** @brief The Copy into frame, and what the viewer then holds: the tiles the copy makes equal to the newest capture, the others unknown. */
  void applyScroll( ScreenShareViewerTiles& tiles, ScreenShareEncodedFrame& frame, qint64 now_msecs );
  /** @brief True when the previous capture with the scroll applied equals the newest one over rect. */
  [[nodiscard]] bool isEqualAfterScroll( const QRect& rect ) const;
  /** @brief Keeps what choice encoded in the memo and counts the tile. */
  void tally( const ScreenShareTileChoice& choice );
  void remember( const QPair<quint64, quint16>& key, const QByteArray& bytes );
  /** @brief work( 0 .. jobs - 1 ), on up to m_threads threads (this one among them) when there are enough; returns when every job is done. */
  void forEachTile( int jobs, const std::function<void( int job )>& work );
  /** @brief True, with its colour, when every pixel of tile index is one. */
  [[nodiscard]] bool isSolid( int index, quint32* color ) const;
  void resetViewer( ScreenShareViewerTiles& tiles ) const;
  /** @brief A slot for a tile of hash in viewer's cache: its own when it has one (a refresh), else a free one, else the least recently used. */
  [[nodiscard]] qint32 takeSlot( ScreenShareViewerTiles& tiles, quint64 hash, bool lossy ) const;

  ScreenShareConfig m_config;
  ScreenShareDamage m_damage;
  int m_threads = 1;   ///< encodeThreads, or the machine's cores
  QThreadPool m_pool;  ///< the helpers: m_threads - 1
  QHash<QUuid, ScreenShareViewerTiles> m_viewers;
  ScreenShareVideoDetector m_video;
  bool m_optimizeForVideo = false;
  int m_videoTiles = 0;           ///< the last capture's moving tiles, a scroll's left out
  quint64 m_scrollGeneration = 0; ///< the damage's generation hasScroll() last looked at
  bool m_scrollFound = false;
  QRect m_scrollBand;             ///< where the band is in the newest capture
  int m_scrollDy = 0;             ///< it came from m_scrollBand moved by this many rows in the previous one
  QPoint m_cursor{ -1, -1 };
  QImage m_cursorShape;
  QPoint m_cursorHotSpot;
  quint64 m_cursorSerial = 0;

  QHash<QPair<quint64, quint16>, QByteArray> m_memo; ///< (tile hash, codec << 8 | quality) -> bytes; empty bytes: the indexed format refused it at that limit.
  QList<QPair<quint64, quint16>> m_memoOrder;        ///< The oldest first: what goes when the memo is over its bytes.
  qint64 m_memoBytes = 0;

  quint64 m_tilesFill = 0;
  quint64 m_fills = 0;
  quint64 m_tilesIndexed = 0;
  quint64 m_tilesJpegMoving = 0;
  quint64 m_tilesJpegStill = 0;
  quint64 m_tilesRefreshed = 0;
  quint64 m_cacheRefs = 0;
  quint64 m_memoHits = 0;
  quint64 m_memoMisses = 0;
  quint64 m_bytesIndexed = 0;
  quint64 m_bytesJpeg = 0;
  quint64 m_tilesWebp = 0;      ///< WebP lossless
  quint64 m_tilesWebpLossy = 0; ///< WebP lossy, moving or still
  quint64 m_bytesWebp = 0;
  quint64 m_keyframes = 0;
  quint64 m_scrollCopies = 0;
  quint64 m_scrollRows = 0;
};

#endif // MM_SCREENSHAREENCODER_H
