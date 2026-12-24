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

#ifndef MM_WINDOWALERTINTERFACE_H
#define MM_WINDOWALERTINTERFACE_H

class QWindow;

/**
 * @class WindowAlertInterface
 * @brief A window's taskbar button flashed by the system itself, until the window comes in front.
 *
 * **For the one case QWindow::alert() refuses**: Qt alerts only a window
 * it believes inactive, and a window activated inside its own thread while
 * Windows kept another program in front (ForegroundProbeInterface) is
 * active for Qt -- its alert() returns without a flash. The flash itself
 * is Qt's (FlashWindowEx on the taskbar button), here asked directly and
 * kept until the window is in front. **Never an activation**: the person's
 * keyboard stays where it is. One real adapter (Windows), a fake in the
 * tests, none elsewhere, where QWindow::alert() is the only flash.
 */
class WindowAlertInterface
{
public:
  WindowAlertInterface() = default;
  virtual ~WindowAlertInterface() = default;
  WindowAlertInterface( const WindowAlertInterface& ) = delete;
  WindowAlertInterface& operator=( const WindowAlertInterface& ) = delete;
  WindowAlertInterface( WindowAlertInterface&& ) = delete;
  WindowAlertInterface& operator=( WindowAlertInterface&& ) = delete;

  /** @brief Flashes chat_window's taskbar button, the main window's when null, until that window comes to the foreground. */
  virtual void flashUntilForeground( QWindow* chat_window ) = 0;

  /** @brief Ends the flash of chat_window's taskbar button, the main window's when null, before it is in front; nothing when it does not flash. */
  virtual void stopFlashing( QWindow* chat_window ) = 0;
};

#endif // MM_WINDOWALERTINTERFACE_H
