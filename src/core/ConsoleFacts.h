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


#ifndef MM_CONSOLEFACTS_H
#define MM_CONSOLEFACTS_H

#include "ConsoleScope.h"

#include <QString>

class ConsoleServer;

/**
 * @struct ConsoleFacts
 * @brief What the interface shows of the console: whether one runs, how it was started, where, and who is connected -- never a password.
 *
 * **Deliberately facts, not the configuration**: the role file holds the
 * passwords, so only whether there are any, and the highest scope they
 * reach, leave the server. Built on Core's thread, published with the
 * application's state.
 */
struct ConsoleFacts
{
  /** @brief The facts of console_server as it is now; a null one is a console that does not run. */
  [[nodiscard]] static ConsoleFacts of( const ConsoleServer* console_server );

  bool on = false;
  bool debug = false;                               /**< --console-debug: any program may do anything, no password. */
  bool hasPasswords = false;                        /**< A role file, or Settings' own password: a program must present one. */
  ConsoleScope reachableScope = ConsoleScope::None; /**< The highest scope a connection can reach: debug, the highest role (or `user` with none), capped. */
  QString fileRootFolder;                           /**< The running console's file root: --console-file-root's, or the folder chosen in Settings; empty for none. */
  QString address;                                  /**< The local socket's full name, what a program connects to. */
  int connectedCount = 0;
  ConsoleScope highestConnectedScope = ConsoleScope::None;

  bool operator==( const ConsoleFacts& ) const = default;
};

#endif // MM_CONSOLEFACTS_H
