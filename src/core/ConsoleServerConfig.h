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


#ifndef MM_CONSOLESERVERCONFIG_H
#define MM_CONSOLESERVERCONFIG_H

#include "ConsoleAuthPause.h"
#include "ConsoleFileRoot.h"
#include "ConsolePasswordFile.h"
#include "ConsoleScope.h"

/**
 * @brief How a ConsoleServer starts: the role passwords, the instance's cap, the debug start, the file root.
 *
 * **Default-constructed is the safe start**: no password file, no cap, no
 * debug, no file root -- every connection holds `user`, never `admin`, and
 * names no file: the secure default for a console nobody bothered to
 * protect. `--console-debug` is the one start that gives `debug`, and it
 * excludes the other three (CoreBootstrap refuses the combination before a
 * ConsoleServer is built).
 */
struct ConsoleServerConfig
{
  ConsolePasswordFile passwords;              /**< --console-password-file; empty: no file, every connection starts at `user` (capped). */
  ConsoleScope maxScope = ConsoleScope::Admin; /**< --console-max-scope; Admin is "no cap" (`debug` is never reached by a cap). */
  bool debug = false;                          /**< --console-debug: every connection holds `debug`, no password, the debug commands registered. */
  ConsoleFileRoot fileRoot;                    /**< --console-file-root; empty: a path argument needs `admin`. */
  ConsoleAuthPause authPause;                  /**< The wait after a wrong password; no flag: the tests give a shorter one. */
};

#endif // MM_CONSOLESERVERCONFIG_H
