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


#ifndef MM_SCREENSHAREVIEWCONTROLLER_H
#define MM_SCREENSHAREVIEWCONTROLLER_H

#include "BoundedThreadStop.h"
#include "ScreenShareFramePayload.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QPoint>
#include <QThread>

#include <atomic>
#include <memory>

class ScreenShareDecodeWorker;

/**
 * @class ScreenShareViewController
 * @brief The viewer's half: decodes the sharer's parts onto the picture, off the session's thread, and hands out the picture once per frame.
 *
 * Lives on the session's thread (Core's); the canvas lives on
 * "ScreenShareDecode", a thread of its own, through a
 * ScreenShareDecodeWorker. **No pixel is touched on Core's thread**:
 * submit() queues a part, frameDecoded() comes back once a frame's last
 * part is applied -- the session acks then, after decoding and before any
 * painting -- and picture() is the newest frame's own copy, never the
 * canvas the worker writes. A test runs it inline (no thread, every call
 * direct).
 */
class ScreenShareViewController : public QObject
{
  Q_OBJECT
public:
  /**
   * @param cache_bytes The tile cache's budget, as the viewer's Ready tells the sharer.
   * @param threaded False in the tests: the worker on this thread, every part applied inside submit().
   * @param parent The owner; null for a parentless controller.
   */
  ScreenShareViewController( qint64 cache_bytes, bool threaded, QObject* parent = nullptr );
  ~ScreenShareViewController() override;

  /** @brief The longest the end waits for the decoding thread: past it the thread is left running (BoundedThreadStop). */
  static constexpr int c_decodeStopMsecs = 3000;

  /**
   * @brief Ends the decoding thread within c_decodeStopMsecs; nothing is decoded after it. Once: later calls are Ended.
   *
   * The worker talks to this object by signals only, so nothing is left to cut before its thread may be left running.
   * @param category Where a thread left running is said: the session's.
   * @return LeftRunning when the thread did not end in time: the caller reports it to the host.
   */
  [[nodiscard]] BoundedThreadStop::Outcome stopDecoding( const QLoggingCategory& category );

  /** @brief The most parts queued for the decoder at once: past it a part is refused, and the session waits for a whole screen. */
  static constexpr int c_maxPartsInFlight = 64;

  /**
   * @brief Queues one part for the canvas, in arrival order.
   * @return False when c_maxPartsInFlight are waiting already: the part is dropped, counted in partsDropped().
   */
  [[nodiscard]] bool submit( const ScreenShareFramePayload& part );
  /** @brief The parts submit() refused while the decoder was behind. */
  [[nodiscard]] quint64 partsDropped() const noexcept { return m_partsDropped; }
  /** @brief The thread the parts are decoded on; null inline. A test holds the decoder through it to fill the queue. */
  [[nodiscard]] QThread* decodingThread() const noexcept { return mp_thread.get(); }

  /** @brief The newest frame's picture, Format_RGB32; null before the first frame is done. */
  [[nodiscard]] const QImage& picture() const noexcept { return m_picture; }
  [[nodiscard]] QPoint cursorPosition() const noexcept { return m_cursor; }
  [[nodiscard]] const QImage& cursorShape() const noexcept { return m_cursorShape; }
  [[nodiscard]] QPoint cursorHotSpot() const noexcept { return m_cursorHotSpot; }
  [[nodiscard]] quint64 framesDecoded() const noexcept { return m_framesDecoded; }
  [[nodiscard]] quint64 decodeFailures() const noexcept { return m_decodeFailures; }
  [[nodiscard]] quint64 cacheHits() const noexcept { return m_cacheHits; }
  [[nodiscard]] int cachedTiles() const noexcept { return m_cachedTiles; }
  [[nodiscard]] const QHash<int, quint64>& operationsApplied() const noexcept { return m_operationsApplied; }
  /** @brief The last failure's words; empty while none. */
  [[nodiscard]] const QString& lastFailure() const noexcept { return m_lastFailure; }
  [[nodiscard]] int pictureWidth() const noexcept { return m_picture.width(); }
  [[nodiscard]] int pictureHeight() const noexcept { return m_picture.height(); }

signals:
  /** @brief A frame's last part was applied (ok), or skipped after a failure (not ok: the picture needs a keyframe). */
  void frameDecoded( quint32 frame_seq, bool ok );
  /** @brief picture() is a new frame. */
  void pictureChanged();
  /** @brief Internal: hands a part to the worker on its thread. */
  void partSubmitted( const ScreenShareFramePayload& part );

private:
  void onFrameDone( quint32 frame_seq, bool ok, const QImage& picture, const QPoint& cursor, const QImage& cursor_shape, const QPoint& cursor_hot_spot,
                    quint64 cache_hits, int cached_tiles, const QHash<int, quint64>& operations_applied );
  void onPartFailed( quint32 frame_seq, const QString& reason );

  std::unique_ptr<QThread> mp_thread; ///< the decoding thread when threaded; released, never destroyed, if it outlives c_decodeStopMsecs
  ScreenShareDecodeWorker* mp_worker;
  bool m_threaded;
  QImage m_picture;
  QPoint m_cursor{ -1, -1 };
  QImage m_cursorShape;
  QPoint m_cursorHotSpot;
  quint64 m_framesDecoded = 0;
  quint64 m_partsDropped = 0;
  /** Parts submitted and not applied yet; shared with the worker's connection, which may outlive this object on its thread. */
  std::shared_ptr<std::atomic<int>> mp_partsInFlight = std::make_shared<std::atomic<int>>( 0 );
  quint64 m_decodeFailures = 0;
  quint64 m_cacheHits = 0;
  int m_cachedTiles = 0;
  QHash<int, quint64> m_operationsApplied;
  QString m_lastFailure;
};

#endif // MM_SCREENSHAREVIEWCONTROLLER_H
