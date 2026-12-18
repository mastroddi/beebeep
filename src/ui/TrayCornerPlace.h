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

#ifndef MM_TRAYCORNERPLACE_H
#define MM_TRAYCORNERPLACE_H

#include <QPoint>
#include <QRect>
#include <QSize>

/**
 * @class TrayCornerPlace
 * @brief Where a small window goes to stand by the taskbar's clock, whichever side of the screen the taskbar is on.
 *
 * Pure geometry, so every side and every desktop is tried without one.
 *
 * - **The tray's icon, when the system tells where it is**: the corner of
 *   its screen nearest to it (a panel on top, a Mac's menu bar).
 * - **Else the side the desktop reserves**: its taskbar is the widest strip
 *   between the screen and what is left of it; the clock ends the line of
 *   writing on a horizontal one, and is at the bottom of a vertical one.
 * - **Nothing reserved** (a taskbar that hides itself, an X11 desktop of
 *   several screens, which tells none of them): the bottom, lifted by the
 *   height of an ordinary taskbar rather than laid over its clock.
 *
 * Always inside what is left of the screen, and never over the tray's icon.
 */
class TrayCornerPlace
{
public:
  /** @brief A screen as it is. A plain data holder. */
  struct ScreenArea
  {
    QRect geometry;
    QRect available; /**< Without the taskbar, the Dock, the menu bar. */
  };

  /**
   * @brief The window's top left.
   * @param screen The screen it goes on.
   * @param tray The tray icon's place on the desktop; empty when the system does not tell.
   * @param size The window's.
   * @param right_to_left The line of writing, which a horizontal taskbar follows.
   */
  [[nodiscard]] static QPoint positionOf( const ScreenArea& screen, const QRect& tray, const QSize& size, bool right_to_left ) noexcept;
};

#endif // MM_TRAYCORNERPLACE_H
