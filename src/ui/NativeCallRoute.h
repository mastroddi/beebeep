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

#ifndef MM_NATIVECALLROUTE_H
#define MM_NATIVECALLROUTE_H

#include <QMutex>
#include <QPointer>

#include <functional>

/**
 * @class NativeCallRoute
 * @brief Where a call from another thread (an Android native method, on Android's own thread) is posted: one context, one act.
 *
 * The owner sets the context and the act; post(), from any thread, posts
 * the act to the context's thread and returns at once. Under a mutex that
 * set() and clear() take too: once clear() returns nothing more is posted,
 * and what was posted before is dropped with the context by Qt -- so the
 * owner's destructor, or the context's end, never races a call already on
 * its way. **Deliberately no queue**: a call while nothing is set is
 * dropped (post() says so), never held for later.
 */
class NativeCallRoute final
{
public:
  NativeCallRoute() = default;
  NativeCallRoute( const NativeCallRoute& ) = delete;
  NativeCallRoute& operator=( const NativeCallRoute& ) = delete;

  /** @brief From now on post() runs act on context's thread; replaces what was set. clear() it before context ends. */
  void set( QObject* context, std::function<void()> act );

  /** @brief Nothing is posted after this returns. */
  void clear();

  /** @brief Posts the act to its context, from any thread. @return False, nothing posted, while nothing is set. */
  bool post();

private:
  QMutex m_mutex;
  QPointer<QObject> mp_context;
  std::function<void()> m_act;
};

#endif // MM_NATIVECALLROUTE_H
