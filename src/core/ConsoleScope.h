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


#ifndef MM_CONSOLESCOPE_H
#define MM_CONSOLESCOPE_H

#include <QtGlobal>

/**
 * @brief What a console connection may do, and what a console command needs: four levels, nested.
 *
 * `read` looks and never changes anything outside its own connection;
 * `user` does what a person does from the GUI; `admin` ends the process,
 * cuts the node off, changes who may talk to it or reads outside
 * BeeBEEP's own folders; `debug` holds the harness's own commands. A
 * command runs when its scope is not above the connection's.
 *
 * **Explicit values, append-only**: a scope is printed in `help`, named in
 * the role file and compared, so a value never moves. `None` is a
 * connection that has not authenticated yet, and the scope of `auth`.
 */
enum class ConsoleScope : quint8
{
  None = 0,
  Read = 1,
  User = 2,
  Admin = 3,
  Debug = 4,
  NumConsoleScopes
};

#endif // MM_CONSOLESCOPE_H
