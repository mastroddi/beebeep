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


#ifndef MM_HANDEDFUTUREWATCHER_H
#define MM_HANDEDFUTUREWATCHER_H

#include "ThreadHandOff.h"

#include <QFutureWatcher>

/**
 * @class HandedFutureWatcher
 * @brief A QFutureWatcher whose task's results are marked for ThreadSanitizer: the task releases handed() after its last addResult(), the watcher's owner acquires it before reading one, and the destructor acquires it before the results go.
 *
 * Qt orders a pool task's result before the thread that reads it, and
 * the last reference that destroys it, with locks and counts inside a Qt
 * built without the sanitizer, which then reports the hand-off as a race
 * that is not there. **Deliberately a mark, never a suppression**: a
 * suppression would hide a real race in the same code later. Elsewhere
 * than under the sanitizer the mark is nothing.
 */
template<typename T>
class HandedFutureWatcher : public QFutureWatcher<T>
{
public:
  explicit HandedFutureWatcher( QObject* parent = nullptr ) : QFutureWatcher<T>( parent ) {}

  /** @brief Before the base destroys its future, and with it the results the task wrote. */
  ~HandedFutureWatcher() override { m_handed.acquire(); }

  /** @brief The task's way back: released by the task after its last addResult(), acquired before a result is read. */
  [[nodiscard]] const ThreadHandOff::Mark& handed() const noexcept { return m_handed; }

private:
  ThreadHandOff::Mark m_handed;
};

#endif // MM_HANDEDFUTUREWATCHER_H
