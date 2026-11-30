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

#ifndef MM_CONSOLEGUIANSWERROUTE_H
#define MM_CONSOLEGUIANSWERROUTE_H

#include <QMutex>
#include <QObject>

#include <functional>

/**
 * @class ConsoleGuiAnswerRoute
 * @brief The way back from the window's thread to the console: posts an
 * answer to the console's thread, until the console closes the route.
 *
 * A `gui_*` command runs on the window's thread and its answer must reach
 * the console on its own -- which may have stopped meanwhile (Settings
 * switched it off, on another thread). A QPointer checked there would race
 * the console's destructor; this route posts under a mutex that close()
 * takes too, so once close() returns nothing more is posted, and what was
 * posted before is dropped with the receiver by Qt.
 *
 * **Deliberately shared** (`std::shared_ptr`): each answer on its way holds
 * the route, which outlives the console that closed it.
 */
class ConsoleGuiAnswerRoute final
{
public:
  /** @param receiver Whose thread the answers run on; close() before it is destroyed. */
  explicit ConsoleGuiAnswerRoute( QObject* receiver ) noexcept;

  /** @brief Posts answer to the receiver's thread; nothing once closed. Callable from any thread. */
  void post( std::function<void()> answer );

  /** @brief No answer is posted after this returns: the receiver's destructor calls it. */
  void close();

private:
  QMutex m_mutex;
  QObject* mp_receiver; /**< Null once closed; read and cleared under m_mutex. */
};

#endif // MM_CONSOLEGUIANSWERROUTE_H
