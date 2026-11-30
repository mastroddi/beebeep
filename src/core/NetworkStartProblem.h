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


#ifndef MM_NETWORKSTARTPROBLEM_H
#define MM_NETWORKSTARTPROBLEM_H

#include <QtGlobal>

/**
 * @brief Why the network thread did not start: what NetworkManager::start() names, Core keeps and the window says on top.
 *
 * **A state the person must read, not a log line**: while it lasts
 * BeeBEEP is offline, nobody finds it and nothing is sent, so the cause is
 * kept by Core (Core::networkStartProblem()) for the banner and the
 * console's `status`. NetworkStartProblemWords gives each value its word.
 * **Explicit values, append-only**: the word travels, the number never
 * does, but the numbering stays stable for whoever stores one.
 * NumNetworkStartProblems bounds a walk.
 */
enum class NetworkStartProblem : quint8
{
  None = 0,         /**< Started, or not tried yet. */
  NoPort = 1,       /**< No TCP port could be bound at all, not even one the system picks. */
  PasswordKeys = 2, /**< The network password's keys could not be derived, the encryption library failing (PasswordKeysMemory is the want of memory); never a fallback to clear, so no network. */
  PasswordUnreadable = 3, /**< A network password is wanted but the keyring did not give it (locked, access denied); never the open network an absent one would be. */
  PasswordMissing = 4,    /**< A network password is wanted but none is stored (a write that failed, a store made new): no network until it is typed again, never the open one. */
  DiscoveryPortBusy = 5,  /**< The TCP side started, but another program holds the UDP discovery port: nobody is found nor finds us by discovery, an address still links. Cleared when a retry binds it. */
  PasswordKeysMemory = 6, /**< The network password's keys could not be derived for want of free memory: tried again by itself (ServiceHost), never a fallback to clear. PasswordKeys is then the library's own failure. */
  NumNetworkStartProblems
};

#endif // MM_NETWORKSTARTPROBLEM_H
