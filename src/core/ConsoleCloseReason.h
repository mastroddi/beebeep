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

#ifndef MM_CONSOLECLOSEREASON_H
#define MM_CONSOLECLOSEREASON_H

#include <QtGlobal>

/**
 * @brief Why the console closes every connection: the farewell's `code`.
 *
 * ConsoleServer::closeAll() sends each authenticated connection one
 * `consoleClosing` event with the reason's word and text, then cuts it.
 * ConsoleCloseReasonWords gives each value its word and its text.
 * **Explicit values, append-only**: the word travels, the number never
 * does, but the numbering stays stable for whoever stores one.
 * NumConsoleCloseReasons bounds a walk.
 */
enum class ConsoleCloseReason : quint8
{
  SwitchedOff = 0, /**< The person switched the console off in Settings. */
  Quitting = 1,    /**< The process ends in order: `quit`, a signal, the GUI's Quit, the session's end. */
  NumConsoleCloseReasons
};

#endif // MM_CONSOLECLOSEREASON_H
