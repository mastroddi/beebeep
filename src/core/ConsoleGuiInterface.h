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

#ifndef MM_CONSOLEGUIINTERFACE_H
#define MM_CONSOLEGUIINTERFACE_H

#include <QJsonObject>
#include <QString>
#include <QStringList>

/**
 * @class ConsoleGuiInterface
 * @brief What the console may ask of a window: the settings the window keeps itself (`status` and `set`), and its menu bar, its theme, the screen it shows -- the `gui_*` commands.
 *
 * **Plain types only, no QtGui**: core, and the headless relay built on it
 * alone, never link QtGui; the GUI executable implements this on its side
 * (ConsoleGuiController) and hands it to ConsoleServer::setGui(). A start
 * with no window hands nothing, and the commands answer `noWindow`.
 *
 * **The window's own settings** -- the text size, the search field, the
 * Users list's two -- are a person's preferences like those Core keeps: the
 * console tells and sets them at the same scopes. The window alone reads and
 * writes them, so a start without one neither has nor changes them.
 *
 * **The `gui_*` commands are for the screenshots of the guides and the
 * site**, taken by a script in one run: a screen opened by name rather than
 * by a click at a pixel a layout may move. They exist in the debug scope only
 * (`--console-debug`): a program on an installation's console never
 * rearranges the window of the person using it.
 */
class ConsoleGuiInterface
{
public:
  virtual ~ConsoleGuiInterface() = default;

  /** @brief Shows or hides the desktop window's menu bar (a phone and a tablet have none either way). */
  virtual void setMenuBarVisible( bool visible ) = 0;

  /**
   * @brief Shows or hides the warnings that a program is on the console -- for this run only, never saved.
   *
   * Two warnings: the banner over every screen and the notice on the
   * Console page. They are how the person at the window knows a program
   * watches or acts; only a debug connection (`--console-debug`, which
   * whoever started BeeBEEP chose) of a Debug build may hide them, for the
   * screenshots, where the program is the one taking them. A released
   * build never calls this: the console refuses the command first.
   */
  virtual void setConsoleBannerVisible( bool visible ) = 0;

  /** @brief The theme modes setThemeMode() takes, e.g. "light". */
  [[nodiscard]] virtual QStringList themeModes() const = 0;

  /**
   * @brief Puts the window in mode, as Settings > Appearance does (saved like it).
   * @return False for a mode themeModes() does not hold: nothing changed.
   */
  virtual bool setThemeMode( const QString& mode ) = 0;

  /** @brief The text sizes setTextSize() takes, e.g. "large". */
  [[nodiscard]] virtual QStringList textSizes() const = 0;

  /**
   * @brief Puts the window's text at size, as Settings > Appearance does (saved like it).
   * @return False for a size textSizes() does not hold: nothing changed.
   */
  virtual bool setTextSize( const QString& size ) = 0;

  /**
   * @brief The window's own settings as they are now, by the names `status` and `set` give them: `textSize` ("Large"), `alwaysShowSearch`, `compactList`, `showDeviceNames`.
   *
   * **The one function called from any thread**, never posted: `status`
   * answers while the window is busy. A change made in the window, or
   * through the setters here, is in it as soon as it is made.
   */
  [[nodiscard]] virtual QJsonObject viewSettings() const = 0;

  /** @brief "Always show the search field", as the person's choice. */
  virtual void setAlwaysShowSearch( bool always_shown ) = 0;

  /** @brief The Users list's "Compact list", as the person's choice. */
  virtual void setCompactList( bool compact ) = 0;

  /** @brief The Users list's "Show device names", as the person's choice. */
  virtual void setShowDeviceNames( bool shown ) = 0;

  /** @brief The screens showScreen() opens, e.g. "settings/privacy". */
  [[nodiscard]] virtual QStringList screens() const = 0;

  /**
   * @brief The screens of screens() a Debug build alone opens: their properties act (a backup started, a password tried) or show what is not so (a progress made up).
   *
   * A released build keeps them listed and the console refuses them,
   * `debugBuildOnly`, before showScreen() is called: a program on the
   * console of an installation never starts a backup or tries a password
   * in the person's name, nor makes the window say what did not happen.
   */
  [[nodiscard]] virtual QStringList debugBuildScreens() const = 0;

  /**
   * @brief Opens screen as a person reaching it would, in its tab.
   * @param screen One of screens().
   * @param arguments What the screen needs to know: `chatId` for "chat", `userId` for "user"; `properties`, a state set on it.
   * @return False for a screen screens() does not hold, one whose argument names nothing or whose property it does not take,
   *         or one the window cannot reach now (the first start once the profile is confirmed): nothing opened.
   */
  virtual bool showScreen( const QString& screen, const QJsonObject& arguments ) = 0;
};

#endif // MM_CONSOLEGUIINTERFACE_H
