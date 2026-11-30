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


#ifndef MM_CONSOLECOMMANDMANAGER_H
#define MM_CONSOLECOMMANDMANAGER_H

#include "CommandManager.h"

class QLocalSocket;

/**
 * @brief ConsoleServer's command registry: CommandManager on the console's client, a QLocalSocket.
 *
 * The console's guard (ConsoleServer::guard()) compares the scope each
 * command and argument was registered with against the connection's
 * scope. Authentication itself runs before dispatch(), in
 * ConsoleServer::handleCommand(): "auth" must be callable while every
 * other command is blocked, and an unauthenticated line must not even
 * learn which commands exist.
 */
using ConsoleCommandManager = CommandManager<QLocalSocket>;

#endif // MM_CONSOLECOMMANDMANAGER_H
