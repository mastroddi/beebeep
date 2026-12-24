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

#ifndef MM_WINDOWSWINDOWALERT_H
#define MM_WINDOWSWINDOWALERT_H

#include "WindowAlertInterface.h"

#include <QPointer>
#include <QWindow>

/**
 * @class WindowsWindowAlert
 * @brief Windows only: FlashWindowEx on the main window's taskbar button, FLASHW_TRAY | FLASHW_TIMERNOFG.
 *
 * Qt's own flash (QWindow::alert(), the same FLASHW_TRAY) with Windows'
 * "until the window comes to the foreground" in place of Qt's timer.
 * **The window is set once QML made it** (setWindow()); before that, or
 * after it is gone, a flash asked does nothing.
 */
class WindowsWindowAlert : public WindowAlertInterface
{
public:
  /** @brief The window whose taskbar button flashes when no chat's own is named: the main window, once loaded. */
  void setWindow( QWindow* p_window ) noexcept { mp_window = p_window; }

  void flashUntilForeground( QWindow* chat_window ) override;
  void stopFlashing( QWindow* chat_window ) override;

private:
  /** @brief FlashWindowEx with flags on chat_window, the main one when null. */
  void flash( QWindow* chat_window, unsigned long flags ) const;

  QPointer<QWindow> mp_window;
};

#endif // MM_WINDOWSWINDOWALERT_H
