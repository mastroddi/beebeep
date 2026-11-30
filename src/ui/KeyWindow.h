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

#ifndef MM_KEYWINDOW_H
#define MM_KEYWINDOW_H

#include <QList>

class QWindow;

/**
 * @class KeyWindow
 * @brief Which window "Close Window" (Cmd+W) closes: the one in front, as on every Mac, else the main window.
 *
 * A game's window or a call's own window in front is the one the person
 * means; the main window is closed only when none of BeeBEEP's windows
 * has the focus (the menu bar used with another application's window in
 * front). The window is closed through its own close(), so its own
 * closing handler decides where it goes.
 */
class KeyWindow
{
public:
  KeyWindow() = delete;

  /**
   * @brief Returns the window to close, or nullptr when there is none.
   * @param focus_window QGuiApplication::focusWindow(): the window with the keyboard, ours or none.
   * @param main_windows The engine's root windows: the main window, the fallback.
   */
  [[nodiscard]] static QWindow* toClose( QWindow* focus_window, const QList<QWindow*>& main_windows );
};

#endif // MM_KEYWINDOW_H
