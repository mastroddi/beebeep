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
#ifndef MM_WINDOWSHOWER_H
#define MM_WINDOWSHOWER_H

#include <QtGlobal>

class QWindow;

/**
 * @class WindowShower
 * @brief Desktop-only. Brings the main window back in sight as it was left: normal, maximized or full screen.
 *
 * **The one way back**, never QWindow::show() or showNormal(): the two are
 * one, and ask for the normal size, so a maximized BeeBEEP came back small
 * from the tray, the taskbar and a notification's click.
 *
 * showWithoutFocus() is what a new message does with "Bring BeeBEEP to the front" on.
 * Out of the tray, up from the taskbar, above the other windows -- **never
 * activated**: the person may be typing somewhere else, and a letter typed
 * there must not land in a chat. The window's own state is kept: a maximized
 * one comes back maximized.
 *
 * **Absent on Wayland** (isSupported()): there a program may neither raise
 * its window nor know that it is minimized, so the setting would promise
 * what never happens.
 */
class WindowShower
{
public:
  /**
   * @brief Shows window if hidden or minimized, in the state it had before; nothing else about it changes, nor for a null window.
   *
   * Neither raised nor activated here: who wants it in front asks for both after it.
   */
  static void showAsItWas( QWindow* window );

  /** @brief Whether this desktop lets a program show its window without taking the focus. */
  [[nodiscard]] static bool isSupported();

  /** @brief Shows window, if hidden or minimized, and raises it, never activating it; nothing for a null window. */
  static void showWithoutFocus( QWindow* window );

private:
  /** What Qt's platforms read when they map a window: shown, not activated (QWidget's WA_ShowWithoutActivating sets the same). */
  static constexpr auto c_showWithoutActivating = "_q_showWithoutActivating";

#if defined( Q_OS_WIN )
  /**
   * @brief showWithoutFocus() on Windows' own windows, with Windows' own calls.
   *
   * **Deliberately not Qt's**: Qt activates every window it takes out of the taskbar, so what the person was typing elsewhere went
   * into a chat; it shows a hidden maximized window at its normal size; and its raise() leaves a covered one behind the program in use.
   * **Rejected a hook that refuses the activation**: Windows then leaves no window in use, and what is typed goes nowhere.
   */
  static void bringUpOnWindows( QWindow& window );
#elif defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  /**
   * @brief Tells X11's window manager, of a window still hidden, that it comes up normal and that the person has not touched it.
   *
   * **Needed although Qt writes the second itself**: taking the minimized state away, Qt maps the window at once and writes it only
   * at the show after that. The window manager reads either: now and then the window took the keyboard.
   */
  static void prepareForX11sMap( const QWindow& window );
#endif
};

#endif // MM_WINDOWSHOWER_H
