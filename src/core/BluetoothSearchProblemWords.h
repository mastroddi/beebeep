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

#ifndef MM_BLUETOOTHSEARCHPROBLEMWORDS_H
#define MM_BLUETOOTHSEARCHPROBLEMWORDS_H

#include "BluetoothSearchProblem.h"

#include <QString>

/**
 * @namespace BluetoothSearchProblemWords
 * @brief Each BluetoothSearchProblem's word, as the console's `status` carries it.
 *
 * **English, not translated**: the word is for a program and its log; Find
 * users says the cause to a person in its own translated sentence, chosen
 * by the value.
 */
namespace BluetoothSearchProblemWords
{

/** @brief The problem's word: "none", "passwordKeys", "poweredOff", "noAdapter", "locationOff", "permission", "refused"; empty for NumBluetoothSearchProblems. */
[[nodiscard]] QString problemWord( BluetoothSearchProblem problem );

} // namespace BluetoothSearchProblemWords

#endif // MM_BLUETOOTHSEARCHPROBLEMWORDS_H
