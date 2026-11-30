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


#ifndef MM_SCREENSHARESYNTHETICSOURCE_H
#define MM_SCREENSHARESYNTHETICSOURCE_H

#include "ScreenShareSourceInterface.h"

#include <QSize>

#include <functional>

/**
 * @class ScreenShareSyntheticSource
 * @brief A scripted screen for the tests and the headless instances: the same picture at the same time on every run.
 *
 * Two patterns. **"still"**: a desktop with a title bar, a sidebar and
 * lines of "text" -- a handful of colours, never changing: everything goes
 * lossless, so the viewer's picture must end equal to it (pictureHash).
 * **"office"**: the same desktop with a list scrolling up, a photograph (a
 * smooth gradient of many colours) gliding across and a blinking caret --
 * what an office screen does, with moving and still areas side by side.
 * The pointer turns on a circle; its shape is an arrow, sent once.
 * Everything is drawn from the clock, never from the wall.
 */
class ScreenShareSyntheticSource : public ScreenShareSourceInterface
{
public:
  /** @brief Milliseconds, monotonic: only differences count. */
  using Clock = std::function<qint64()>;

  ScreenShareSyntheticSource( const QSize& size, const QString& pattern, Clock clock );

  bool start( QString* error ) override;
  void stop() override;
  [[nodiscard]] QImage newestFrame() override;
  [[nodiscard]] QPoint cursorPosition() const override;
  [[nodiscard]] QImage cursorShape( QPoint* hot_spot ) const override;
  [[nodiscard]] quint64 cursorShapeSerial() const override { return 1; }
  [[nodiscard]] QString title() const override;
  [[nodiscard]] QString failure() const override { return QString(); }
  [[nodiscard]] bool refused() const override { return false; }

  /** @brief The frame at msecs after the start, as newestFrame() would give it then. */
  [[nodiscard]] QImage frameAt( qint64 msecs ) const;

private:
  QSize m_size;
  bool m_office;
  Clock m_clock;
  qint64 m_startedAtMsecs = 0;
  bool m_started = false;
};

#endif // MM_SCREENSHARESYNTHETICSOURCE_H
