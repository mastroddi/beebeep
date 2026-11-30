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

#ifndef MM_SCREENSHAREQTCAPTURESOURCE_H
#define MM_SCREENSHAREQTCAPTURESOURCE_H

#include "ScreenShareCaptureFrames.h"
#include "ScreenShareSourceInterface.h"

#include <memory>

/**
 * @class ScreenShareQtCaptureSource
 * @brief The encoder's side of the real screen: the newest frame from the frames the GUI part's capture fills, mapped only when the encoder asks.
 *
 * Made by the session from the GUI part's ScreenShareCaptureHandle; used
 * on the encoder's thread. The capture itself (ScreenShareQtCapture)
 * lives on the GUI thread and is never touched from here: start() only
 * reads whether it failed already, stop() leaves the capture to the GUI
 * part (the session tells it).
 *
 * newestFrame() copies the newest frame out of the frames' lock, then,
 * outside it, **maps it and copies its plane's bytes -- never
 * QVideoFrame::toImage()**, which blocked for good in a windowless probe
 * (X11, Qt 6.12's FFmpeg backend) -- and only when a new frame came; a
 * screen that does not change sends none on some platforms, and the last
 * one serves.
 */
class ScreenShareQtCaptureSource : public ScreenShareSourceInterface
{
public:
  explicit ScreenShareQtCaptureSource( std::shared_ptr<ScreenShareCaptureFrames> frames );

  bool start( QString* error ) override;
  void stop() override {}
  [[nodiscard]] QImage newestFrame() override;
  [[nodiscard]] QPoint cursorPosition() const override;
  [[nodiscard]] QImage cursorShape( QPoint* hot_spot ) const override;
  [[nodiscard]] quint64 cursorShapeSerial() const override { return 0; }
  [[nodiscard]] QString title() const override;
  [[nodiscard]] QString failure() const override;
  [[nodiscard]] bool refused() const override;

private:
  std::shared_ptr<ScreenShareCaptureFrames> mp_frames;
  quint64 m_lastSerial = 0;
  QImage m_lastImage;
};

#endif // MM_SCREENSHAREQTCAPTURESOURCE_H
