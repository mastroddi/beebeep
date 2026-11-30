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


#ifndef MM_QTWINDOWFRAMEGRABBER_H
#define MM_QTWINDOWFRAMEGRABBER_H

#include "ScreenshotWindow.h"

#include <QCapturableWindow>
#include <QImage>
#include <QList>
#include <QObject>

#include <functional>

/**
 * @class QtWindowFrameGrabber
 * @brief The other programs' windows through Qt Multimedia's QWindowCapture, and one frame of one of them: macOS and Linux X11.
 *
 * **One frame, then the capture stops**: a session, a QWindowCapture and a
 * video sink for each grab, gone with its answer, so a thumbnail and the
 * picture itself may run side by side. **An answer always comes**: the
 * first frame, the capture's error, or "no frame" after timeoutMsecs (a
 * capture may give frames only when the window changes). **BeeBEEP's own
 * windows are left out** of the list: Qt names them by handle. On macOS
 * the list asks for Screen Recording the first time; on Windows BeeBEEP
 * does not use this class (WindowsWindowGrabber says why).
 *
 * **Deliberately nothing of X11 off the xcb platform**: Qt Multimedia's
 * X11 list, QCapturableWindow::isValid() and the capture itself ask X with
 * no error handler of their own. On xcb Qt's platform plugin installs one
 * that swallows X's errors, and a window that has gone ends in the
 * capture's error; on any other platform of an X11 session (offscreen,
 * minimal) Xlib's default handler ends the process -- for a window that
 * has gone, and for the list itself when no window manager runs. There
 * the list is empty and a grab answers with an error, isAvailable() false.
 * **Nothing on macOS off the cocoa platform** either: Qt Multimedia takes
 * the id of a QWindow of BeeBEEP's for an NSView and sends it a message,
 * which under offscreen or minimal ends the process; there isAvailable()
 * is false too.
 * **A window Qt no longer lists is refused before Qt sees it**, an empty
 * one too, with one answer at once; a window closed after this check
 * still reaches Qt and ends in the capture's error.
 */
class QtWindowFrameGrabber : public QObject
{
  Q_OBJECT
public:
  /** @brief How long a grab waits for its first frame. */
  static constexpr int c_defaultTimeoutMsecs = 3000;

  explicit QtWindowFrameGrabber( QObject* parent = nullptr );

  /** @brief False on an X11 session under a platform other than xcb, where Qt Multimedia would ask X with nobody to catch its errors, and on macOS under a platform other than cocoa. */
  [[nodiscard]] static bool isAvailable();

  /** @brief Qt's capturable windows that carry a title, BeeBEEP's left out; each id valid until the next call. */
  [[nodiscard]] QList<ScreenshotWindow> windows();
  /** @brief One frame of the window the last windows() named window_id. */
  void grab( const QString& window_id, std::function<void( const QImage& picture, const QString& error )> done );
  /** @brief One frame of window; one not listed by Qt any more, or an empty one, answers at once with an error. */
  void grab( const QCapturableWindow& window, std::function<void( const QImage& picture, const QString& error )> done );

  void setTimeoutMsecs( int timeout_msecs ) noexcept { m_timeoutMsecs = timeout_msecs; }

private:
  QList<QCapturableWindow> m_listed;
  int m_timeoutMsecs = c_defaultTimeoutMsecs;
};

#endif // MM_QTWINDOWFRAMEGRABBER_H
