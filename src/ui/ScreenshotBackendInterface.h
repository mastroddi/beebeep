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


#ifndef MM_SCREENSHOTBACKENDINTERFACE_H
#define MM_SCREENSHOTBACKENDINTERFACE_H

#include "ScreenshotWindow.h"

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

class QWindow;

/**
 * @class ScreenshotBackendInterface
 * @brief What ScreenshotTaker needs from the platform: hide BeeBEEP's windows, know they are gone, grab one screen, show them again; list the other programs' windows and grab one.
 *
 * A small BeeBEEP-owned seam over QWindow and QScreen, which have none of
 * their own -- the same shape as VoiceRecorderBackendInterface: one real
 * adapter (QtScreenshotBackend), one fake for the tests, and the taker's
 * order of things (hide, wait, grab, show, save) proven against the fake.
 */
class ScreenshotBackendInterface
{
public:
  virtual ~ScreenshotBackendInterface() = default;

  /** @brief The screens a picture can be taken of, by name, in the platform's order. */
  [[nodiscard]] virtual QStringList screenNames() const = 0;
  /** @brief The screen of the BeeBEEP window in use, the one with the keyboard: the one a screenshot is taken of unless the user chose. */
  [[nodiscard]] virtual int currentScreen() const = 0;
  /**
   * @brief Hides every visible BeeBEEP window, remembering each one's state.
   * @param asking_window The window the picture is asked from, the one to come back in front; null when nobody said.
   */
  virtual void hideWindows( QWindow* asking_window ) = 0;
  /** @brief True once every window hideWindows() hid is off the screen. */
  [[nodiscard]] virtual bool windowsHidden() const = 0;
  /** @brief Shows again what hideWindows() hid, as each one was; the window that asked in front, with the keyboard, and no other takes it meanwhile. */
  virtual void showWindows() = 0;
  /**
   * @brief Grabs screen_index at its native resolution, the windows hidden.
   * @param screen_index An index into screenNames().
   * @param done Called once, with the picture, or a null image and why (a portal, a permission): at once or later.
   */
  virtual void grab( int screen_index, std::function<void( const QImage& picture, const QString& error )> done ) = 0;

  /** @brief False where the platform cannot list windows or picks them itself (a Wayland session's portal). */
  [[nodiscard]] virtual bool canListWindows() const = 0;
  /** @brief The other programs' windows a user would pick, front to back: shown, titled, not minimized; BeeBEEP's own left out. */
  [[nodiscard]] virtual QList<ScreenshotWindow> windows() = 0;
  /**
   * @brief Grabs the window window_id itself, covered or not, at its native resolution: nothing is hidden for it.
   * @param window_id An id from windows(); a window gone since then gives a null image and an error.
   * @param done Called once, with the picture, or a null image and why: at once or later.
   */
  virtual void grabWindow( const QString& window_id, std::function<void( const QImage& picture, const QString& error )> done ) = 0;
};

#endif // MM_SCREENSHOTBACKENDINTERFACE_H
