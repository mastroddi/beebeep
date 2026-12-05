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

#ifndef MM_WINDOWHIDER_H
#define MM_WINDOWHIDER_H

#include <QObject>

#include <functional>

class QWindow;

/**
 * @class WindowHider
 * @brief Desktop-only. Puts the main window away: to the system tray where the desktop has one, minimized where it has none.
 *
 * The one place for that choice: the window's close button with "Closing
 * the window minimizes to the system tray" on (Main.qml), and the Hide
 * action, Ctrl+M (Main.cpp). **Deliberately minimized, never hidden, with
 * no tray**: a hidden window with no tray icon has no way back but
 * starting BeeBEEP again -- stock GNOME, with no AppIndicator extension,
 * has no tray at all.
 *
 * **The tray is asked at every call, through the function given**: an
 * extension may come or go while BeeBEEP runs. Main.cpp passes
 * QSystemTrayIcon::isSystemTrayAvailable() (Qt Widgets, which this class
 * does not link, so a test passes its own answer).
 */
class WindowHider : public QObject
{
  Q_OBJECT

public:
  /**
   * @param tray_available Answers whether the desktop shows a system tray now; must stay callable for this object's life.
   * @param parent Optional QObject parent.
   */
  explicit WindowHider( std::function<bool()> tray_available, QObject* parent = nullptr );

  /** @brief Whether the desktop shows a system tray now -- where hide() sends the window, and whether Settings > Window says it minimizes instead. */
  [[nodiscard]] Q_INVOKABLE bool isTrayAvailable() const;

  /** @brief Hides window to the tray, or minimizes it where the desktop has no tray; nothing for a null window. */
  Q_INVOKABLE void hide( QWindow* window ) const;

  /**
   * @brief The window's close button pressed: does what action (a CloseActionSetting name) says, and logs it once.
   *
   * Minimize: minimized to the taskbar. HideInTray: hide(). Quit: nothing
   * here -- the caller lets the close happen. An unknown name is the
   * platform's default.
   * @return True when the window was put away and the close must be refused; false for Quit.
   */
  Q_INVOKABLE bool closeWindow( QWindow* window, const QString& action ) const;

private:
  std::function<bool()> m_trayAvailable;
};

#endif // MM_WINDOWHIDER_H
