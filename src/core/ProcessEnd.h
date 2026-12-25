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

#ifndef MM_PROCESSEND_H
#define MM_PROCESSEND_H

#include <QStringList>

#include <functional>
#include <optional>

/**
 * @class ProcessEnd
 * @brief What main() does last, once everything of ours is torn down: starts BeeBEEP again when asked, and ends fast when a thread was left running.
 *
 * **Deliberately the start first**: the fast end never returns, so a
 * restart asked by a restore or a separate identity would be lost with it,
 * its options too. Starting a program takes nothing from the thread left
 * behind.
 */
class ProcessEnd
{
public:
  ProcessEnd() = delete;

  /**
   * @brief Starts relaunch, if any; then, with a thread left running (ThreadsLeftRunning), ends the process with no global teardown.
   * @param exit_code What the run returned.
   * @param relaunch The program and its arguments to start; none or empty starts nothing.
   * @param start_detached Starts a program that outlives this one; false when it could not.
   * @param end_now Ends the process at once with a code, no static destroyed; main()'s never returns.
   */
  static void finish( int exit_code, const std::optional<QStringList>& relaunch, const std::function<bool( const QString&, const QStringList& )>& start_detached,
                      const std::function<void( int )>& end_now );
};

#endif // MM_PROCESSEND_H
