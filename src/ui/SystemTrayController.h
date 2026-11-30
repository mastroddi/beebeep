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

#ifndef MM_SYSTEMTRAYCONTROLLER_H
#define MM_SYSTEMTRAYCONTROLLER_H

#include "AppAction.h"
#include "DesktopNotifier.h"
#include "TrayClickTarget.h"
#include "TrayMenu.h"

#include <QMenu>
#include <QSystemTrayIcon>

class QSettings;

/**
 * @class SystemTrayController
 * @brief Desktop-only. Owns the one QSystemTrayIcon that is both this installation's minimize-to-tray mechanism and its DesktopNotifier backend.
 *
 * Not ported from the legacy codebase's GuiSystemTray 1:1 -- that class
 * wrapped the same Qt class but reached into old's own singleton
 * Settings::instance() throughout; this one takes the QSettings it needs
 * by reference, same as every other QSettings-backed piece of state in
 * this rewrite (see Log::isPanicModeEnabled()/setPanicModeEnabled() for
 * the exact same free-standing "no dedicated Settings class exists yet"
 * pattern this class's own minimizeToTrayEnabled property follows).
 *
 * **Compiled and linked only on desktop** (`#if !defined( Q_OS_ANDROID )
 * && !defined( Q_OS_IOS )` at every call site, mirroring Main.cpp's own
 * existing no-gui/single-instance guards) -- `QSystemTrayIcon` isn't a
 * concept mobile OSes have, and pulls in Qt6::Widgets, a dependency this
 * project otherwise has no reason to link at all.
 *
 * **The window's close button puts the window away by default**
 * (minimizeToTrayEnabled, true unless the settings say otherwise), as
 * Telegram does on Windows and Linux: a person who closes the window keeps
 * receiving messages, and Quit stays in the tray's menu and the app's own.
 * **Deliberately always on macOS, whatever the settings say**: there the
 * window closes and the application stays in the Dock, as every Mac
 * application does; Settings shows no switch for it.
 *
 * **A left-click on the icon shows the window, the menu is the right
 * click's** (Telegram's way). Right-click is handled by Qt itself once a
 * context menu is assigned (`QSystemTrayIcon::setContextMenu()`). A tray
 * that reports no activation at all (GNOME's AppIndicator) has only the
 * menu, where Show is the first entry.
 *
 * **Its menu is AppActions', not its own**: "Show" and "Quit" are the
 * same AppAction objects the menu bar offers -- one label, one
 * translation, and src/app/Main.cpp acts on them once for every surface.
 * This class only shows their text and calls their trigger().
 *
 * **A click opens the chat it was about, or the chat list**:
 * `QSystemTrayIcon::messageClicked()` is a single global signal with no
 * per-message id, so TrayClickTarget decides what the click reports --
 * the last notification's chat where the system shows one at a time,
 * the chat list (ID_INVALID) where earlier ones stay listed and more than
 * one chat was shown, never another chat than the one clicked.
 */
class SystemTrayController : public DesktopNotifier
{
  Q_OBJECT
  Q_PROPERTY( bool minimizeToTrayEnabled READ isMinimizeToTrayEnabled WRITE setMinimizeToTrayEnabled NOTIFY minimizeToTrayEnabledChanged )

public:
  /**
   * @brief Constructs the tray icon (shown immediately -- present for the whole life of the process, not just while minimized) and its menu (TrayMenu).
   * @param settings This installation's own settings store, for the persisted minimizeToTrayEnabled preference; must outlive this controller.
   * @param show_action AppActions::show(), offered as the menu's "Show" and triggered by a left-click on the icon; must outlive this controller.
   * @param quit_action AppActions::quit(), offered as the menu's "Quit"; must outlive this controller.
   * @param notifications Whose switch the menu's "Show notifications" shows and sets; must outlive this controller.
   * @param balloons Whether this system shows one balloon at a time or keeps earlier ones clickable (TrayClickTarget).
   * @param parent Optional QObject parent.
   */
  SystemTrayController( QSettings& settings, AppAction& show_action, AppAction& quit_action, NotificationController& notifications,
                        TrayClickTarget::Mode balloons, QObject* parent = nullptr );

  /** @brief Raises a tray balloon notification, silent where the system allows it -- see DesktopNotifier::show() and playsItsOwnSound(). */
  void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) override;

  /**
   * @brief True only when the last balloon carried Windows' notification sound.
   *
   * **Silent on Windows too**: QSystemTrayIcon offers no way to ask the
   * balloon for silence, so show() sends it itself with Windows asked for
   * none (SilentTrayBalloon) and BeeBEEP plays its own beep. Only when Qt's
   * tray icon cannot be reached does the balloon go through Qt, with
   * Windows' sound: then this answers true for it, and no beep is added.
   * False on macOS and Linux, whose balloon makes no sound.
   */
  [[nodiscard]] bool playsItsOwnSound() const noexcept override;

  /** @brief Whether the main window's own close button puts the window away instead of quitting: true by default, always on macOS -- see this class's own header comment. */
  [[nodiscard]] bool isMinimizeToTrayEnabled() const;
  void setMinimizeToTrayEnabled( bool enabled );

  /**
   * @brief A second line under "BeeBEEP" in the tray icon's tooltip; empty removes it.
   *
   * With the window hidden in the tray, the tooltip is the one place a
   * person sees that a program is connected to the console
   * (ConsoleController::bannerText()).
   */
  void setToolTipLine( const QString& line );

signals:
  void minimizeToTrayEnabledChanged();

private:
  void onActivated( QSystemTrayIcon::ActivationReason reason );

  QSettings& m_settings;
  AppAction& m_showAction;
  QSystemTrayIcon m_trayIcon;
  TrayMenu m_menuActions;
  QMenu m_menu;
  TrayClickTarget m_clickTarget;
  bool m_lastBalloonSounds{ false }; // Windows: the last balloon went through Qt, with Windows' sound

};

#endif // MM_SYSTEMTRAYCONTROLLER_H
