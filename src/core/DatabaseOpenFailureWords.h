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

#ifndef MM_DATABASEOPENFAILUREWORDS_H
#define MM_DATABASEOPENFAILUREWORDS_H

#include "DatabaseOpenFailure.h"

#include <QString>

/**
 * @namespace DatabaseOpenFailureWords
 * @brief Each DatabaseOpenFailure's word, as the console's `status` and the window's state carry it.
 *
 * **English, not translated**: the word is for a program and its log; the
 * window says the cause to a person in its own translated sentence,
 * chosen by the word.
 */
namespace DatabaseOpenFailureWords
{

/** @brief The failure's word: "none", "wrongPassword", "newerBuild", "cannotOpen"; empty for NumDatabaseOpenFailures. */
[[nodiscard]] QString failureWord( DatabaseOpenFailure failure );

} // namespace DatabaseOpenFailureWords

#endif // MM_DATABASEOPENFAILUREWORDS_H
