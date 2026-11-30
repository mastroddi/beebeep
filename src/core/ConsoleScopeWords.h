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


#ifndef MM_CONSOLESCOPEWORDS_H
#define MM_CONSOLESCOPEWORDS_H

#include "ConsoleScope.h"

#include <QString>
#include <QStringList>

/**
 * @namespace ConsoleScopeWords
 * @brief The console's words for ConsoleScope, both ways: `help`, the banner, `auth`'s reply, the role file and the command line all read them from here.
 *
 * **Words, never numbers, outside the process**: `"read"`, `"user"`,
 * `"admin"`, `"debug"`, and `"none"` for a connection that has not
 * authenticated yet.
 */
namespace ConsoleScopeWords
{

/** @brief "none", "read", "user", "admin", "debug". */
[[nodiscard]] QString scopeWord( ConsoleScope scope );

/** @brief The scope a word names, exactly (lowercase); false when it names none. */
[[nodiscard]] bool scopeFromWord( const QString& word, ConsoleScope* scope );

/** @brief Every scope's word, indexed by its value -- what CommandManager::setScopeNames() takes. */
[[nodiscard]] QStringList scopeWords();

} // namespace ConsoleScopeWords

#endif // MM_CONSOLESCOPEWORDS_H
