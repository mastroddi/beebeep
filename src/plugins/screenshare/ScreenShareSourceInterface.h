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


#ifndef MM_SCREENSHARESOURCEINTERFACE_H
#define MM_SCREENSHARESOURCEINTERFACE_H

#include <QImage>
#include <QPoint>
#include <QString>

/**
 * @class ScreenShareSourceInterface
 * @brief Where the sharer's frames come from: the real capture (Qt Multimedia) or a scripted synthetic screen for the tests.
 *
 * **Pulled, not pushed**: the encoder asks for the newest frame when a
 * viewer's window has room, so a slow viewer never queues old screens --
 * a real capture keeps only its newest frame. Created on the session's
 * thread, then used only on the encoder's (ScreenShareEncodeWorker), so an
 * implementation needs no lock of its own beyond what its own threads
 * share with that one.
 */
class ScreenShareSourceInterface
{
public:
  virtual ~ScreenShareSourceInterface() = default;

  /** @brief Starts producing frames; false (and why) when the screen cannot be captured. */
  virtual bool start( QString* error ) = 0;
  virtual void stop() = 0;
  /** @brief The newest frame, Format_RGB32; null while none came yet. */
  [[nodiscard]] virtual QImage newestFrame() = 0;
  /** @brief The pointer on the captured screen in its pixels, (-1, -1) while it is elsewhere. */
  [[nodiscard]] virtual QPoint cursorPosition() const = 0;
  /** @brief The pointer's shape (Format_ARGB32) and its hot spot; null when unknown. */
  [[nodiscard]] virtual QImage cursorShape( QPoint* hot_spot ) const = 0;
  /** @brief Grows each time cursorShape() changes: the encoder sends a shape only to a viewer that has not had this one. */
  [[nodiscard]] virtual quint64 cursorShapeSerial() const = 0;
  /** @brief "Screen 1", a window's title: what the viewer's window says. */
  [[nodiscard]] virtual QString title() const = 0;
  /** @brief Why the capture stopped by itself (refused, the screen gone, the portal closed); empty while it works. */
  [[nodiscard]] virtual QString failure() const = 0;
  /** @brief Whether failure(), or start()'s false, is the system refusing BeeBEEP the screen -- a permission not granted -- rather than a capture that broke. */
  [[nodiscard]] virtual bool refused() const = 0;
};

#endif // MM_SCREENSHARESOURCEINTERFACE_H
