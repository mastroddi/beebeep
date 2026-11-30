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


#ifndef MM_WINDOWSWINDOWGRABBER_H
#define MM_WINDOWSWINDOWGRABBER_H

#include "ScreenshotWindow.h"

#include <QImage>
#include <QList>
#include <QString>

/**
 * @class WindowsWindowGrabber
 * @brief Windows only: the windows Alt+Tab would offer, and one of them grabbed by the window itself.
 *
 * **Deliberately not Qt's QWindowCapture here**, measured on Windows 11:
 * its list holds what nobody picks and what its own capture then refuses
 * (the taskbar, the desktop, a minimized window, a cloaked "Settings"),
 * and gives no window handle to sort them by; a window whose picture does
 * not change gives no frame at all (none in 3 s), and the pointer is
 * always drawn into it. **The list is the one Alt+Tab shows**: shown, not
 * cloaked, titled, not a tool window, not owned (unless it asks to be on
 * the taskbar), not minimized -- Windows draws nothing for a minimized
 * window -- not "Not responding" (its picture would be asked of a program
 * that does not answer), with an area, in Z order. **The picture is PrintWindow's with
 * PW_RENDERFULLCONTENT**: the window's own content, what covers it left
 * out, a browser's or a video's included, the title bar in it, no
 * pointer, cut to the frame Windows draws (without the invisible resize
 * border), in device pixels, after one composition pass (a window just
 * shown would come out black); about 50 ms a window. A window is never
 * restored, raised or moved for it.
 */
class WindowsWindowGrabber
{
public:
  WindowsWindowGrabber() = delete;

  /** @brief The windows a user would pick, front to back; those of except_process_id left out (0: none). */
  [[nodiscard]] static QList<ScreenshotWindow> windows( quint32 except_process_id );

  /** @brief The picture of window_id, or a null image and why in error. */
  [[nodiscard]] static QImage grab( const QString& window_id, QString* error );
};

#endif // MM_WINDOWSWINDOWGRABBER_H
