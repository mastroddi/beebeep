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

#ifndef MM_MAINTHREADBACKTRACE_H
#define MM_MAINTHREADBACKTRACE_H

/**
 * @namespace MainThreadBacktrace
 * @brief Has the main thread write its own backtrace into the log when a watchdog finds it not answering.
 *
 * install() puts a handler on a real-time signal; writeNow(), from a watchdog's thread, sends that signal to the main
 * thread, whose handler writes the frames it stands in straight to a file descriptor: the function it is blocked in,
 * and every caller down to main(). Our own frames come out as `beebeep(+0x1a2b3c)`, an offset in the executable, and
 * the header names the executable's build id: the symbols kept for that build turn each offset into a function, a file
 * and a line, inlined calls included. **Nothing personal**: addresses and the names of libraries only.
 *
 * **Deliberately written by the main thread itself**: a backtrace is only taken by the thread it describes, and the
 * main thread, blocked in a call, still runs a signal's handler. SA_RESTART resumes the call it interrupted, so the
 * process goes on as it was after the trace.
 *
 * **Deliberately one descriptor of its own for the whole process**, never the log file's: the handler may run at any
 * moment, and a descriptor number the log's rotation closes could meanwhile be given to another file (the database),
 * which would then receive the trace. This one is reserved at the first use and never closed: Log points it at each
 * file it opens with dup2(), which swaps what the number refers to in one step, and at the console while there is no
 * file. The handler only ever writes to that number.
 *
 * Linux only for now: on macOS install() does nothing until its unwinding is proven there, and Android, iOS and
 * Windows have no such signal path.
 */
namespace MainThreadBacktrace
{

/**
 * @brief Installs the handler; on the main thread, once the log is installed.
 * @return Whether a trace can be asked: false where it is not supported, or when the signal already has a handler of
 * someone else's (left as it is).
 */
bool install();

/** @brief Whether install() succeeded; from any thread. */
[[nodiscard]] bool isInstalled() noexcept;

/**
 * @brief Points the trace's descriptor at the log file now open, or at the console; called by Log at every open.
 * @param log_fd The open log file's descriptor, or -1 when there is no file.
 */
void followLogFile( int log_fd ) noexcept;

/**
 * @brief Asks the main thread for its backtrace and waits until it is written; from any thread but the main one.
 *
 * **Never two at once**: a request while another is under way returns false at once.
 * @param timeout_msecs How long to wait: a thread in an uninterruptible system call takes the signal only when the
 * call returns.
 * @return Whether the trace was written within timeout_msecs.
 */
bool writeNow( int timeout_msecs );

} // namespace MainThreadBacktrace

#endif // MM_MAINTHREADBACKTRACE_H
