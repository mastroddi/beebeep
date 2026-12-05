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

#ifndef MM_THREADSLEFTRUNNING_H
#define MM_THREADSLEFTRUNNING_H

/**
 * @class ThreadsLeftRunning
 * @brief How many threads this process gave up waiting for and left running (BoundedThreadStop): a fact of the whole process.
 *
 * One decision reads it, in one place: main() ends the process without the global teardown when it is above zero at the
 * end (the statics of Qt Multimedia and ours must not be destroyed under a thread still inside a device). A plugin's code
 * a left thread may still run stays mapped by itself: QPluginLoader never unmaps a library (PreventUnloadHint).
 *
 * **Deliberately process-wide state, not an injected object**: the threads it counts belong to the process, its reader
 * sits at its very end (main()'s return, after every object of ours is gone), and a plugin reports through
 * PluginHostInterface, which forwards here. Never reset: a thread once left running stays so for the process's life.
 */
class ThreadsLeftRunning
{
public:
  ThreadsLeftRunning() = delete;

  /** @brief One more thread left running; thread-safe. */
  static void note() noexcept;

  /** @brief How many threads were left running since the process started; thread-safe. */
  [[nodiscard]] static int count() noexcept;
};

#endif // MM_THREADSLEFTRUNNING_H
