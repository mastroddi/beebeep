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

#ifndef MM_CONSOLEGUICONTROLLER_H
#define MM_CONSOLEGUICONTROLLER_H

#include "ConsoleGuiInterface.h"

#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <QPointer>

class ListSearchSetting;
class ThemeController;
class UserListLayout;

/**
 * @class ConsoleGuiController
 * @brief The window's side of the console: the settings the window keeps itself, for `status` and `set`, and the `gui_*` commands -- the menu bar, the theme, the screen shown -- for the screenshots of the guides and the site.
 *
 * **The window's settings are told from a copy** (viewSettings()), made
 * again at each change of one of them, whoever made it: the console reads
 * it on its own thread while this one may be busy.
 *
 * Main.cpp hands it to ConsoleServer::setGui() (core never links QtGui,
 * so the interface it implements has plain types only), and to QML as
 * `consoleGuiController`: Main.qml's menu bar follows menuBarHidden, and
 * Shell.qml sets itself as shell, whose showScreen() and screenNames hold
 * the one table of the screens a name opens. **Nothing here navigates**:
 * where a screen is and how it is reached stays the Shell's business.
 *
 * **One name outside the Shell, held here**: "first-start", the screen
 * Main.qml shows instead of the Shell until the profile is confirmed.
 * FirstRunScreen.qml sets itself as firstStartScreen; the name opens it
 * only while it is up (nothing can bring it back once the profile is
 * confirmed), and sets on it the one state a tap reaches, its page
 * ("step": one it shows here, refused otherwise) -- never the profile,
 * never the database password, never "Get started".
 *
 * **And one more, "restore"**: the screen Main.qml shows while a backup
 * waits for its password (BackupRestoreScreen.qml sets itself as
 * restoreScreen), which nothing else replaces until BeeBEEP starts again.
 * It takes the password typed ("typedPassword") and a press of Restore
 * ("restoreAsked"), the password first: a real try, its real answer.
 * Like the Shell's "backup" names, a Debug build's only (debugBuildScreens()):
 * a released BeeBEEP never tries a password in the person's name.
 *
 * `--hide-menu-bar` gives the menu bar's state at start; the console
 * changes it while the window runs. The console's own warnings (the
 * banner, the Console page's notice) are always shown at start: only a
 * debug connection of a Debug build hides them, for that run.
 */
class ConsoleGuiController : public QObject, public ConsoleGuiInterface
{
  Q_OBJECT
  /** @brief True while the desktop menu bar is hidden. */
  Q_PROPERTY( bool menuBarHidden READ isMenuBarHidden NOTIFY menuBarHiddenChanged )
  /** @brief True while the console's warnings (the banner, the Console page's notice) are hidden by gui_set_console_banner; false at every start. */
  Q_PROPERTY( bool consoleBannerHidden READ isConsoleBannerHidden NOTIFY consoleBannerHiddenChanged )
  /** @brief The Shell, set by Shell.qml as it comes up; null before, and on the first-run and recovery screens. */
  Q_PROPERTY( QObject* shell READ shell WRITE setShell NOTIFY shellChanged )
  /** @brief The first-run screen, set by FirstRunScreen.qml as it comes up; null once the Shell replaced it. */
  Q_PROPERTY( QObject* firstStartScreen READ firstStartScreen WRITE setFirstStartScreen NOTIFY firstStartScreenChanged )
  /** @brief The restore screen, set by BackupRestoreScreen.qml as it comes up; null without one. */
  Q_PROPERTY( QObject* restoreScreen READ restoreScreen WRITE setRestoreScreen NOTIFY restoreScreenChanged )

public:
  /**
   * @param theme_controller The window's theme and text size; must outlive this controller.
   * @param user_list_layout "Compact list" and "Show device names"; must outlive this controller.
   * @param list_search "Always show the search field"; must outlive this controller.
   * @param menu_bar_hidden The menu bar's state at start (`--hide-menu-bar`).
   * @param parent Optional QObject parent.
   */
  ConsoleGuiController( ThemeController& theme_controller, UserListLayout& user_list_layout, ListSearchSetting& list_search, bool menu_bar_hidden, QObject* parent = nullptr );

  [[nodiscard]] bool isMenuBarHidden() const noexcept;
  [[nodiscard]] bool isConsoleBannerHidden() const noexcept;
  [[nodiscard]] QObject* shell() const noexcept;
  void setShell( QObject* shell );
  [[nodiscard]] QObject* firstStartScreen() const noexcept;
  void setFirstStartScreen( QObject* screen );
  [[nodiscard]] QObject* restoreScreen() const noexcept;
  void setRestoreScreen( QObject* screen );

  void setMenuBarVisible( bool visible ) override;
  void setConsoleBannerVisible( bool visible ) override;
  [[nodiscard]] QStringList themeModes() const override;
  bool setThemeMode( const QString& mode ) override;
  [[nodiscard]] QStringList textSizes() const override;
  bool setTextSize( const QString& size ) override;
  [[nodiscard]] QJsonObject viewSettings() const override;
  void setAlwaysShowSearch( bool always_shown ) override;
  void setCompactList( bool compact ) override;
  void setShowDeviceNames( bool shown ) override;
  /** @brief The Shell's screenNames while it is up, then "first-start" and "restore", always. */
  [[nodiscard]] QStringList screens() const override;
  /** @brief The Shell's debugBuildScreenNames while it is up, then "restore", always. */
  [[nodiscard]] QStringList debugBuildScreens() const override;
  bool showScreen( const QString& screen, const QJsonObject& arguments ) override;

signals:
  void menuBarHiddenChanged();
  void consoleBannerHiddenChanged();
  void shellChanged();
  void firstStartScreenChanged();
  void restoreScreenChanged();

private:
  /** @brief Copies the window's settings as they are now for viewSettings(). */
  void keepViewSettings();

  /** @brief "first-start": back to the screen as it comes up, then the properties given; false for one it does not take. */
  bool showFirstStartScreen( const QJsonObject& arguments );
  /** @brief "restore": the password typed, then Restore pressed if asked; false while no restore screen is up or for a property it does not take. */
  bool showRestoreScreen( const QJsonObject& arguments );

  ThemeController& m_themeController;
  UserListLayout& m_userListLayout;
  ListSearchSetting& m_listSearch;
  mutable QMutex m_viewSettingsMutex; /**< Guards m_viewSettings alone. */
  QJsonObject m_viewSettings;         /**< See viewSettings(): written on this object's thread, read on any. */
  bool m_menuBarHidden;
  bool m_consoleBannerHidden = false;
  QPointer<QObject> mp_shell; /**< Gone with its window: a QPointer, never a dangling call. */
  QPointer<QObject> mp_firstStartScreen; /**< Gone once the Shell replaces it: a QPointer too. */
  QPointer<QObject> mp_restoreScreen; /**< Gone with its window: a QPointer too. */
};

#endif // MM_CONSOLEGUICONTROLLER_H
