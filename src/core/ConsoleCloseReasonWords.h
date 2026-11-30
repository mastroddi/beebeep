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

#ifndef MM_CONSOLECLOSEREASONWORDS_H
#define MM_CONSOLECLOSEREASONWORDS_H

#include "ConsoleCloseReason.h"

#include <QString>

/**
 * @namespace ConsoleCloseReasonWords
 * @brief Each ConsoleCloseReason's word (the farewell's `code`) and its text (the farewell's `reason`).
 *
 * **English, not translated**, as every text of the protocol: it is for
 * a program and its log.
 */
namespace ConsoleCloseReasonWords
{

/** @brief The reason's word, e.g. "switchedOff"; empty for NumConsoleCloseReasons. */
[[nodiscard]] QString closeReasonWord( ConsoleCloseReason reason );

/** @brief The reason's text, e.g. "Interrupted by user"; empty for NumConsoleCloseReasons. */
[[nodiscard]] QString closeReasonText( ConsoleCloseReason reason );

} // namespace ConsoleCloseReasonWords

#endif // MM_CONSOLECLOSEREASONWORDS_H
