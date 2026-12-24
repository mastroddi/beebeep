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


#ifndef MM_QTSCREENSHOTBACKEND_H
#define MM_QTSCREENSHOTBACKEND_H

#include "ScreenshotBackendInterface.h"

#include <QList>
#include <QPointer>
#include <QWindow>

#include <memory>

class QtWindowFrameGrabber;

/**
 * @class QtScreenshotBackend
 * @brief ScreenshotBackendInterface over QGuiApplication's windows and QScreen::grabWindow( 0 ); a window through the platform's own way.
 *
 * **Every BeeBEEP window is hidden**, not the one the user is in (the 5.x
 * hid the floating chat only), and shown again in the state it had --
 * maximized, full screen. **The window that asked comes back last, the only
 * one activated**: with a chat in a window of its own, another shown after it
 * or asked for in its place takes the keyboard, and what is typed next goes
 * to another chat's people. **The picture at the screen's native
 * resolution**: grabWindow() gives the device pixels on a HiDPI screen,
 * never the logical size (the 5.x scaled them down, and shared text came
 * out blurry). **Wayland** answers with an error for now: grabWindow() is
 * black there, the picture has to come through the desktop portal, which
 * the screen share's capture brings.
 *
 * **A window, each platform its own way**: Windows' own calls
 * (WindowsWindowGrabber: the Alt+Tab list, PrintWindow); macOS and X11
 * through Qt Multimedia (QtWindowFrameGrabber); no list on Wayland, whose
 * portal asks the user itself, nor on a phone, nor off the xcb platform of
 * an X11 session (QtWindowFrameGrabber::isAvailable() says why).
 */
class QtScreenshotBackend : public ScreenshotBackendInterface
{
public:
  QtScreenshotBackend();
  ~QtScreenshotBackend() override;
  QtScreenshotBackend( const QtScreenshotBackend& ) = delete;
  QtScreenshotBackend& operator=( const QtScreenshotBackend& ) = delete;
  QtScreenshotBackend( QtScreenshotBackend&& ) = delete;
  QtScreenshotBackend& operator=( QtScreenshotBackend&& ) = delete;

  [[nodiscard]] QStringList screenNames() const override;
  [[nodiscard]] int currentScreen() const override;
  void hideWindows( QWindow* asking_window ) override;
  [[nodiscard]] bool windowsHidden() const override;
  void showWindows() override;
  void grab( int screen_index, std::function<void( const QImage& picture, const QString& error )> done ) override;

  [[nodiscard]] bool canListWindows() const override;
  [[nodiscard]] QList<ScreenshotWindow> windows() override;
  void grabWindow( const QString& window_id, std::function<void( const QImage& picture, const QString& error )> done ) override;

private:
  struct Hidden
  {
    QPointer<QWindow> window;
    Qt::WindowStates states;
  };
  QList<Hidden> m_hidden;
  QPointer<QWindow> mp_askingWindow;
  std::unique_ptr<QtWindowFrameGrabber> mp_frameGrabber; ///< macOS and X11 only
};

#endif // MM_QTSCREENSHOTBACKEND_H
