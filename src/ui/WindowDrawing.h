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
#ifndef MM_WINDOWDRAWING_H
#define MM_WINDOWDRAWING_H

class QQuickWindow;

/**
 * @class WindowDrawing
 * @brief How the windows are drawn: what is asked of Qt before the first one, and what the log says of it.
 */
class WindowDrawing
{
public:
  WindowDrawing() = delete;

  /**
   * @brief Windows only, before the application object exists: a window's redraw is paced by Qt's timer; nothing elsewhere.
   *
   * Qt 6.12.1 delivers a window's update request at the screen's vertical blank, from one thread for all the windows of an
   * adapter, which it keeps while its count of the windows' graphics devices is over zero. A change of the screen makes
   * QDxgiVSyncService start again **with a count of one, however many the windows are**: the next one destroyed stops the
   * thread, and the windows left ask for frames that never come. A click changes nothing on screen until a resize, which
   * draws by another way. With QT_D3D_NO_VBLANK_THREAD set Qt uses its timer, as before that thread existed, and the
   * presentation still follows the screen.
   *
   * **Deliberately leaves the variable as it is when somebody set it**, to any value. To be removed once BeeBEEP is built
   * with a Qt that keeps the count.
   */
  static void paceRedrawsByTimer();

  /** @brief The log gets, once window is first drawn, the graphics API and the adapter in use; again after a lost device. */
  static void logGraphicsOf( QQuickWindow& window );
};

#endif // MM_WINDOWDRAWING_H
