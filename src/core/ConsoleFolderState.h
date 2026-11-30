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

#ifndef MM_CONSOLEFOLDERSTATE_H
#define MM_CONSOLEFOLDERSTATE_H

#include "ConsoleFileRootRefusal.h"

#include <QString>

/**
 * @struct ConsoleFolderState
 * @brief What the Console page's "Folder for files" row shows, as Core's side has just found it.
 */
struct ConsoleFolderState
{
  QString folder;       /**< The folder in force for the console switched on in Settings; empty: no file can be named. */
  bool locked = false;  /**< folder is `--console-file-root`'s: shown, not changeable. */
  bool stored = false;  /**< A folder is saved, good or not: it can be forgotten. */
  ConsoleFileRootRefusal refusal = ConsoleFileRootRefusal::None; /**< Why refusedFolder is not in force. */
  QString refusedFolder; /**< The folder just refused, or the saved one gone bad; empty with no refusal. */
};

#endif // MM_CONSOLEFOLDERSTATE_H
