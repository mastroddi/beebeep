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

#ifndef MM_BROKENPIPESIGNAL_H
#define MM_BROKENPIPESIGNAL_H

/**
 * @namespace BrokenPipeSignal
 * @brief The process's answer to a write into a pipe or socket nobody reads any more: an error from the write, never SIGPIPE's death.
 */
namespace BrokenPipeSignal
{

/**
 * @brief Ignores SIGPIPE for the whole process; nothing on Windows, which has no such signal.
 *
 * **Deliberately the first statement of each main()**: Qt ignores SIGPIPE
 * itself, once for the whole process, right before its first write to a
 * TCP or local socket -- after that a peer that hung up costs a failed
 * write. Before it, SIGPIPE's default ends the process: a log line written
 * to a standard error whose reader is gone (a pipe into a program that
 * ended, a log collector that restarted) killed a headless BeeBEEP or a
 * relay at its first line. Called before any log line, this does what Qt
 * does, only earlier, and closes that window. Linux sends a UDP datagram
 * with MSG_NOSIGNAL and never ignores the signal for it, so a headless
 * start with no TCP peer and no console reply kept the window open for
 * its whole run there.
 */
void ignore() noexcept;

} // namespace BrokenPipeSignal

#endif // MM_BROKENPIPESIGNAL_H
