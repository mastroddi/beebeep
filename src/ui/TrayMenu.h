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

#ifndef MM_TRAYMENU_H
#define MM_TRAYMENU_H

#include <QIcon>
#include <QList>
#include <QObject>

class AppAction;
class NotificationController;
class QAction;

/**
 * @brief The tray icon's menu as actions, in order: Show, a separator, "Turn off notifications" or "Turn on
 * notifications" (what a click does), a separator, Quit.
 *
 * Show and Quit trigger the application's own AppActions, so the menu, the
 * keys and the window's menu bar do one thing each. The middle item is
 * Settings > Notifications' switch itself: a click here changes the
 * setting, and a change there, or from the console, changes the item.
 *
 * **Deliberately an action that says what it does, never a check**
 * (Telegram Desktop's way): "Turn off notifications" with the
 * barred bell while they are on, "Turn on notifications" with the bell
 * while they are off. A desktop's tray menu over D-Bus (GTK's dbusmenu on
 * XFCE) keeps a check column apart from the icon column, so a checkable
 * item without an icon started its label left of the others'; with an
 * icon on every item and no check, the labels line up on every desktop.
 *
 * **Deliberately QAction alone, no QMenu**: QAction lives in Qt GUI, a
 * QMenu in Qt Widgets; SystemTrayController puts these in its QMenu, and
 * this class stays testable under a QGuiApplication.
 *
 * Show carries the app-window icon, Quit the theme's `application-exit`
 * (our cross where the theme has none): a desktop's tray menu over D-Bus
 * draws a theme icon by its name in the panel's own colours. Ours are
 * drawn in the palette's text colour, the bells too. macOS shows no icon
 * in a menu (Qt's default there).
 */
class TrayMenu : public QObject
{
  Q_OBJECT

public:
  /**
   * @param show_action AppActions::show(), the menu's "Show"; must outlive this menu.
   * @param quit_action AppActions::quit(), the menu's "Quit"; must outlive this menu.
   * @param notifications Whose notificationsEnabled the middle item shows and sets; must outlive this menu.
   * @param parent Optional QObject parent.
   */
  TrayMenu( AppAction& show_action, AppAction& quit_action, NotificationController& notifications, QObject* parent = nullptr );

  /** @brief The menu's items in order, the two separators included. */
  [[nodiscard]] QList<QAction*> actions() const;

  /** @brief The notifications item: "Turn off notifications" while they are on, "Turn on notifications" while off. */
  [[nodiscard]] QAction* notificationsAction() const noexcept;

private:
  /** @brief The notifications item's words and bell for the setting now. */
  void showNotificationsState( bool enabled );

  NotificationController& m_notifications;
  QIcon m_bellIcon;
  QIcon m_bellOffIcon;
  QAction* mp_showAction;
  QAction* mp_notificationsAction;
  QAction* mp_quitAction;
  QList<QAction*> m_actions;
};

#endif // MM_TRAYMENU_H
