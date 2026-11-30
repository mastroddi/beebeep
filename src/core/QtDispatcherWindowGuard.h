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

#ifndef MM_QTDISPATCHERWINDOWGUARD_H
#define MM_QTDISPATCHERWINDOWGUARD_H

/**
 * @class QtDispatcherWindowGuard
 * @brief Windows only: keeps every thread's Qt event dispatcher window alive through a `WM_CLOSE`.
 *
 * Each thread's `QEventDispatcherWin32` owns a message-only window
 * (`qt_internal_proc`) and wakes the thread by posting to it. Qt passes
 * `WM_CLOSE` to `DefWindowProc()`, which destroys the window, and
 * `taskkill` without `/F` posts `WM_CLOSE` to every window of the
 * process -- after which posted events never reach that thread again,
 * and the next `Qt::BlockingQueuedConnection` into it
 * (`ServiceHost::stop()`) hangs forever.
 *
 * **Deliberately the window class, not one native event filter per
 * thread**: a filter on a dispatcher sees that dispatcher's messages
 * only, and would need installing on every thread -- Qt's own (the QML
 * loader, the pixmap reader) included, which nothing of ours gets to
 * hook. Every dispatcher window of the process shares one class Qt
 * registers once (`QEventDispatcherWin32_Internal_Widget<address>`), so
 * install() swaps that class's window procedure for one that answers
 * `WM_CLOSE` with 0 and forwards everything else to Qt's -- for windows
 * created later -- and subclasses the windows that already exist. A
 * workaround around a defect in Qt.
 *
 * **Deliberately a best effort**: the class name is a Qt internal. When it
 * is not found install() logs a warning and changes nothing, which
 * leaves Qt's own behavior as it is.
 */
class QtDispatcherWindowGuard
{
public:
  QtDispatcherWindowGuard() = delete;

  /**
   * @brief Protects the dispatcher windows that exist now and every one created later; call once the application object exists.
   *
   * Idempotent: the class is patched once per process, and a window
   * already protected is left alone.
   * @return How many existing dispatcher windows this call protected.
   */
  static int install();
};

#endif // MM_QTDISPATCHERWINDOWGUARD_H
