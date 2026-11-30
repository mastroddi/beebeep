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

#ifndef MM_DOCKREOPENWATCHER_H
#define MM_DOCKREOPENWATCHER_H

#include <QObject>
#include <QWindowList>

#include <functional>

class AppAction;

/**
 * @class DockReopenWatcher
 * @brief macOS: a click on the Dock icon brings back the window put away to the tray, through the tray's own Show.
 *
 * AppKit tells a running app its Dock icon was clicked by a "reopen", which
 * Qt passes on as an application state change to Active delivered even when
 * the application is Active already. So the reopen is exactly an Active
 * that follows an Active: Cmd+Tab, a click on the tray icon or on a
 * notification bring an Active after Inactive, never two in a row. Fed
 * every state, this class triggers the Show action on that second Active
 * when no window of BeeBEEP is on screen -- nothing new to show the window,
 * the tray's own way back.
 *
 * **Deliberately nothing while a window is shown**: a window on screen,
 * the main one or a ring's over it, is macOS's own to bring forward, and
 * a ring must not pull the main window up over itself. A window minimized
 * to the Dock counts as shown: the Dock restores it on its own.
 *
 * **Deliberately the Dock click only**, as WhatsApp, Finder and Safari:
 * Cmd+Tab brings BeeBEEP forward with no window, the macOS rule.
 */
class DockReopenWatcher : public QObject
{
  Q_OBJECT
public:
  /**
   * @param show The action that shows the main window again (the tray's Show); must outlive this object.
   * @param window_shown Answers whether any window of BeeBEEP is on screen now, anyShown() over the application's windows.
   * @param initial_state The application's state now, the one the first change follows.
   * @param parent Optional QObject parent.
   */
  DockReopenWatcher( AppAction* show, std::function<bool()> window_shown, Qt::ApplicationState initial_state, QObject* parent = nullptr );

  /** @brief Whether one of windows is on screen, minimized to the Dock included. */
  [[nodiscard]] static bool anyShown( const QWindowList& windows );

  /** @brief Takes the application's next state; on a reopen with no window shown, triggers the Show action. */
  void onApplicationStateChanged( Qt::ApplicationState state );

private:
  AppAction* mp_show;
  std::function<bool()> m_windowShown;
  Qt::ApplicationState m_previousState;
};

#endif // MM_DOCKREOPENWATCHER_H
