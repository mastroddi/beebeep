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


#ifndef MM_SCREENSHAREDECODEWORKER_H
#define MM_SCREENSHAREDECODEWORKER_H

#include "ScreenShareCanvas.h"
#include "ScreenShareFramePayload.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QPoint>

/**
 * @class ScreenShareDecodeWorker
 * @brief Owns the viewer's canvas on the decoding thread: applies each part, and reports each frame once its last part is in.
 *
 * After a part fails, the rest of the picture cannot be trusted: the parts
 * that follow are skipped -- each frame still reported, as failed -- until
 * a keyframe's first part starts the picture again.
 */
class ScreenShareDecodeWorker : public QObject
{
  Q_OBJECT
public:
  explicit ScreenShareDecodeWorker( qint64 cache_bytes, QObject* parent = nullptr );

public slots:
  void apply( const ScreenShareFramePayload& part );

signals:
  /**
   * @brief A frame's last part was applied (ok) or skipped after a failure (not ok).
   * @param picture The picture after it: an implicitly shared copy, never written again by the worker.
   * @param operations_applied The canvas's count of operations applied, by kind.
   */
  void frameDone( quint32 frame_seq, bool ok, const QImage& picture, const QPoint& cursor, const QImage& cursor_shape, const QPoint& cursor_hot_spot,
                  quint64 cache_hits, int cached_tiles, const QHash<int, quint64>& operations_applied );
  /** @brief A part failed: why, for the log and the counters. */
  void partFailed( quint32 frame_seq, const QString& reason );

private:
  ScreenShareCanvas m_canvas;
  bool m_broken = false;
};

#endif // MM_SCREENSHAREDECODEWORKER_H
