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


#ifndef MM_SCREENSHAREENCODEWORKER_H
#define MM_SCREENSHAREENCODEWORKER_H

#include "ScreenShareConfig.h"
#include "ScreenShareEncodedFrame.h"
#include "ScreenShareEncoder.h"
#include "ScreenShareSourceInterface.h"

#include <QElapsedTimer>
#include <QObject>
#include <QUuid>
#include <QVariantMap>

#include <functional>
#include <memory>

/**
 * @class ScreenShareEncodeWorker
 * @brief The sharer's capture and encoder, on a thread of their own ("ScreenShareEncode"): asked for one viewer's frame, it answers with it.
 *
 * **The session keeps the window, the worker the pixels**: the session
 * asks for a viewer's frame only when that viewer's window has room and no
 * frame of its is being encoded, so a slow viewer never queues work. The
 * newest capture is taken once per capture tick of the session's -- every
 * request of one tick encodes from the same one --, scaled once to
 * maxEdgePixels, and handed to the encoder. A capture that fails by itself
 * is told once (captureFailed()).
 *
 * **Deliberately the session's timer, never a clock of the worker's**: the
 * worker once took a capture only when maxFramesPerSecond's interval had
 * passed on its own clock, and a timer firing a few milliseconds early
 * found it not due and waited a whole period more -- 4.2 frames a second
 * at 5, 7.7 at 15. The tick says "a new capture is due"; a request between
 * two ticks (an ack that opened a window) takes the newest capture there
 * is.
 */
class ScreenShareEncodeWorker : public QObject
{
  Q_OBJECT
public:
  /** @brief Milliseconds, monotonic; the worker's own clock when none is given. */
  using Clock = std::function<qint64()>;

  ScreenShareEncodeWorker( const ScreenShareConfig& config, quint64 seed, std::unique_ptr<ScreenShareSourceInterface> source, Clock clock, QObject* parent = nullptr );
  ~ScreenShareEncodeWorker() override;

  /** @brief Scales a capture down once when its longest edge passes max_edge, smoothly, keeping its shape. */
  [[nodiscard]] static QImage scaledToEdge( const QImage& frame, int max_edge );

public slots:
  void addViewer( const QUuid& viewer, quint32 codecs, quint32 cache_bytes );
  void removeViewer( const QUuid& viewer );
  /**
   * @brief Encodes viewer's next frame from the newest capture: frameEncoded() answers, empty when nothing changed for it.
   * @param capture_tick The session's capture tick: a new capture is taken when it differs from the last one captured (or none was).
   */
  void encode( const QUuid& viewer, bool keyframe, quint64 capture_tick );
  void stopCapture();
  /** @brief "Optimize for video", told to the encoder (ScreenShareEncoder::setOptimizeForVideo()). */
  void setOptimizeForVideo( bool on );
  /** @brief The film detection from empty (ScreenShareEncoder::resetVideoDetection()): the share was paused. */
  void resetVideoDetection();

signals:
  /**
   * @param frame The frame, empty when nothing is to be sent.
   * @param stats The encoder's counters after it.
   * @param screen_hash The MD5 of the capture it came from (as scaled), hex: what a scenario compares with the viewer's picture.
   * @param encode_msecs How long the capture and the encoding took.
   */
  void frameEncoded( const ScreenShareEncodedFrame& frame, const QVariantMap& stats, const QString& screen_hash, int encode_msecs );
  /** @brief The capture stopped by itself; refused: the system does not allow it (ScreenShareSourceInterface::refused()). */
  void captureFailed( const QString& reason, bool refused );

private:
  [[nodiscard]] qint64 now() const;
  void captureIfDue( quint64 capture_tick );

  ScreenShareConfig m_config;
  std::unique_ptr<ScreenShareSourceInterface> mp_source;
  Clock m_clock;
  QElapsedTimer m_monotonic;
  ScreenShareEncoder m_encoder;
  bool m_captured = false;   ///< A capture was taken at all.
  quint64 m_capturedTick = 0; ///< The tick of the newest capture.
  double m_scale = 1.0;
  QString m_screenHash;
  bool m_failed = false;
};

#endif // MM_SCREENSHAREENCODEWORKER_H
