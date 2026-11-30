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

#ifndef MM_CONSOLECONFIG_H
#define MM_CONSOLECONFIG_H

/**
 * @struct ConsoleConfig
 * @brief The console's tunable numbers: how long its farewell may take, how long the window may take to answer.
 *
 * The same four paths as the other parameter families: ConsoleConfigStore
 * names them, the `[Console]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 * Core holds them; ConsoleServer reads them when it says goodbye.
 *
 * **Deliberately bare camelCase fields**: a plain data holder with no
 * invariant of its own, like DefaultChatConfig.
 */
struct ConsoleConfig
{
  int farewellBudgetMsecs{ 300 }; /**< At a quit the person asked for, every connection's farewell shares this one wait; after it, or this long after a stop the event loop outlives, a program that has not read it is cut. */
  int guiTimeoutMsecs{ 5000 };    /**< How long a `gui_*` command waits for the window's answer before replying `interfaceNotAnswering`; the connection's later commands wait with it. */
};

#endif // MM_CONSOLECONFIG_H
