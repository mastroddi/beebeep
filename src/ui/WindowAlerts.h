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

#ifndef MM_WINDOWALERTS_H
#define MM_WINDOWALERTS_H

#include "CoreTypes.h"

#include <QList>
#include <QPointer>
#include <QSet>
#include <QWindow>

/**
 * @class WindowAlerts
 * @brief Which windows were asked to call the person, and for which chats: what says that a window has nothing left to call for.
 *
 * The system ends a window's alert when that window comes in front. With a
 * chat in a window of its own, or read on another device, the message may be
 * read while the window that called for it never comes: its mark would stay
 * for nothing. A null window is the main one, everywhere here.
 */
class WindowAlerts
{
public:
  /** @brief window was asked for chat_id; ID_INVALID for what no reading ends (a call, a game's turn): only seeing the window does. */
  void note( QWindow* window, VNumber chat_id );

  /** @brief window came in front: the system ended its alert, whatever it was for. */
  void seen( QWindow* window );

  /** @brief chat_id was read. @return The windows that called for it and for nothing else still waiting. */
  [[nodiscard]] QList<QWindow*> read( VNumber chat_id );

  /**
   * @brief Ends window's QWindow::alert() before the window is activated; nothing when there is none.
   *
   * **Through Qt's own private slot**: the one its alert( msec ) ends a
   * timed alert with. Its public functions start an alert and never end one.
   * @return False if Qt no longer has it: the mark then stays until the window is in front.
   */
  static bool end( QWindow* window );

private:
  struct Alert
  {
    bool isMain{ true };
    QPointer<QWindow> window; /**< Null for the main one, and for one that is gone. */
    QSet<VNumber> chats;
  };
  QList<Alert> m_alerts; /**< One each window, as many as call now. */
};

#endif // MM_WINDOWALERTS_H
