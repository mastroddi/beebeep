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

#ifndef MM_SCREENSHARECAPTUREFRAMES_H
#define MM_SCREENSHARECAPTUREFRAMES_H

#include <QMutex>
#include <QPoint>
#include <QString>
#include <QVideoFrame>

/**
 * @class ScreenShareCaptureFrames
 * @brief What the sharer's capture, on the GUI side, and its encoder, on Core's side, share: the newest frame, the pointer, the title, a failure.
 *
 * **The one object both sides of a screen share hold** (by
 * `std::shared_ptr`): the capture's Qt Multimedia objects must live on
 * the GUI thread (ScreenShareQtCapture, owned by the GUI part), the
 * encoder reads on a thread of its own, and a frame waits for no
 * publication. Every value is copied in or out under the mutex, nothing
 * more: **the lock is never held across a map, a conversion or an
 * encode** -- newestFrame() hands out a QVideoFrame (implicitly shared)
 * and the reader maps its own copy.
 *
 * Who writes, who reads:
 * - the frame and its serial: written by the thread the capture's sink
 *   delivers on (the backend's, a direct connection); read by the
 *   encoder's thread (ScreenShareQtCaptureSource::newestFrame()).
 * - the pointer: written by the GUI thread's pointer timer; read by the
 *   encoder's thread.
 * - the title: written once on the GUI thread, before the capture is
 *   handed to the session; read on Core's thread and the encoder's.
 * - the failure and whether it is a refusal: written on the GUI thread
 *   (the capture's error slot, the GUI part gone while it captured --
 *   never frames that only stop coming); read on the encoder's thread at
 *   every frame and on Core's thread at the start. **The first failure
 *   stays**: what came after it (the part deleted after a refusal) is a
 *   consequence, not the reason.
 */
class ScreenShareCaptureFrames
{
public:
  ScreenShareCaptureFrames() = default;
  ScreenShareCaptureFrames( const ScreenShareCaptureFrames& ) = delete;
  ScreenShareCaptureFrames& operator=( const ScreenShareCaptureFrames& ) = delete;

  /** @brief The sink's thread: a new frame, the serial grown. */
  void setFrame( const QVideoFrame& frame );
  /** @brief The newest frame (invalid while none came) and its serial (0 then): a copy, mapped by the caller outside the lock. */
  [[nodiscard]] QVideoFrame newestFrame( quint64* serial ) const;
  /** @brief The GUI thread: the pointer in the captured screen's pixels, (-1, -1) off it. */
  void setCursor( const QPoint& cursor );
  [[nodiscard]] QPoint cursor() const;
  /** @brief The GUI thread, before the capture is handed over: "Screen 1". */
  void setTitle( const QString& title );
  [[nodiscard]] QString title() const;
  /** @brief The GUI thread: the capture cannot go on (an error, the part gone); a second failure is ignored. */
  void setFailure( const QString& failure, bool refused );
  /** @brief Why the capture stopped; empty while it works. */
  [[nodiscard]] QString failure() const;
  /** @brief Whether failure() is the system refusing BeeBEEP the screen. */
  [[nodiscard]] bool refused() const;

private:
  mutable QMutex m_mutex;
  QVideoFrame m_frame;
  quint64 m_serial = 0;
  QPoint m_cursor{ -1, -1 };
  QString m_title;
  QString m_failure;
  bool m_refused = false;
};

#endif // MM_SCREENSHARECAPTUREFRAMES_H
