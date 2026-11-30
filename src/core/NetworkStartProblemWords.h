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


#ifndef MM_NETWORKSTARTPROBLEMWORDS_H
#define MM_NETWORKSTARTPROBLEMWORDS_H

#include "NetworkStartProblem.h"

#include <QString>

/**
 * @namespace NetworkStartProblemWords
 * @brief Each NetworkStartProblem's word, as the console's `status` carries it.
 *
 * **English, not translated**: the word is for a program and its log; the
 * window says the cause to a person in its own translated sentence,
 * chosen by the value.
 */
namespace NetworkStartProblemWords
{

/** @brief The problem's word: "none", "noPort", "passwordKeys", "passwordUnreadable", "passwordMissing"; empty for NumNetworkStartProblems. */
[[nodiscard]] QString problemWord( NetworkStartProblem problem );

} // namespace NetworkStartProblemWords

#endif // MM_NETWORKSTARTPROBLEMWORDS_H
