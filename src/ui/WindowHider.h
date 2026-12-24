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
 *
 * **BeeBEEP ends only when asked** (endOnlyWhenAsked()): closing a window
 * -- a game's, a call's, the ring's -- never ends it, whatever the main
 * window is doing. Qt's own rule, the last visible window closed, does not
 * know the main window is in the tray, and a QApplication (the tray needs
 * one) does not even ask it. So the one close that does end BeeBEEP, the
 * main window's with Quit chosen, asks for it: quitRequested().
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

  /** @brief The way back, for Main.qml: WindowShower::showAsItWas(). */
  Q_INVOKABLE void showAsItWas( QWindow* window ) const;

  /** @brief Shows window minimized, whatever else it is: maximized stays its state once brought back (QWindow::showMinimized() would drop it). */
  Q_INVOKABLE void showMinimizedAsItWas( QWindow* window ) const;

  /**
   * @brief What the close button does now for window, given the action chosen (a CloseActionSetting name): its name.
   *
   * The action chosen, but **Minimize on a window already minimized is
   * HideInTray**: the taskbar's "Close window" on a minimized BeeBEEP would
   * otherwise do nothing at all. Not Quit -- a person would lose messages
   * without knowing it.
   *
   * **Quit, whatever was chosen, while the first start is not finished**
   * (setFirstStartPending()): who opened BeeBEEP to have a look can leave it,
   * and there is no profile and no message to lose yet. The caller asks it before the tray's notice and
   * closeWindow(), so the notice comes with it the first time.
   */
  [[nodiscard]] Q_INVOKABLE QString actionFor( QWindow* window, const QString& action ) const;

  /** @brief Who answers whether the first start's pages are still to be finished, asked at every close; none set, they are done. Must stay callable for this object's life. */
  void setFirstStartPending( std::function<bool()> first_start_pending );

  /**
   * @brief The window's close button pressed: does what action (a CloseActionSetting name) says, and logs it once.
   *
   * Minimize: minimized to the taskbar. HideInTray: hide(). Quit:
   * quitRequested(), whatever other window is open -- and the caller lets
   * the close happen. An unknown name is the platform's default.
   * @return True when the window was put away and the close must be refused; false for Quit.
   */
  Q_INVOKABLE bool closeWindow( QWindow* window, const QString& action );

  /**
   * @brief From now on no closed window ends the program: only quitRequested(), and whoever else asks QCoreApplication to quit.
   *
   * Called once, by the program that has a tray or a Dock to come back
   * from. **Not before**: a start that stops at a window of its own (the
   * data folder held by another computer) ends when that window is closed.
   */
  void endOnlyWhenAsked();

signals:
  /** @brief The main window was closed for good: BeeBEEP ends. */
  void quitRequested();

private:
  std::function<bool()> m_trayAvailable;
  std::function<bool()> m_firstStartPending;
};

#endif // MM_WINDOWHIDER_H
