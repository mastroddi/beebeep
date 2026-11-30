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

#ifndef MM_DELIBERATECRASH_H
#define MM_DELIBERATECRASH_H

#include <QString>
#include <QStringList>

/**
 * @namespace DeliberateCrash
 * @brief **Testing only, a Debug build's**: the real ways a process dies, so what the system records of each can be proved.
 *
 * Only `now()` is a Debug build's: a released binary holds no way to crash on request, the console refuses before getting here.
 */
namespace DeliberateCrash
{

/** @brief The kinds: `accessViolation`, `stackOverflow`, `failFast`, `abort`, `pureCall`. */
[[nodiscard]] QStringList kindWords();

/**
 * @brief Ends this process the way kind says; an unknown kind does nothing.
 * @param kind One of kindWords().
 */
void now( const QString& kind );

} // namespace DeliberateCrash

#endif // MM_DELIBERATECRASH_H
