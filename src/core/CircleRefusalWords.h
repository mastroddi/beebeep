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


#ifndef MM_CIRCLEREFUSALWORDS_H
#define MM_CIRCLEREFUSALWORDS_H

#include "CircleRefusal.h"

#include <QString>

/**
 * @namespace CircleRefusalWords
 * @brief Each CircleRefusal's word (the console's `code`) and its text (the console's `error`, the rc reader's log line).
 *
 * **English, not translated**: the text is for a program and its log; a
 * screen that shows a reason to a person says it in its own translated
 * words, chosen by the value.
 */
namespace CircleRefusalWords
{

/** @brief The refusal's word, e.g. "circleCharacterNotAllowed" -- every one names circles, apart from the other tables' codes; empty for None and NumCircleRefusals. */
[[nodiscard]] QString refusalWord( CircleRefusal refusal );

/** @brief The refusal's text, e.g. "the name holds a character that is not allowed"; empty for None and NumCircleRefusals. */
[[nodiscard]] QString refusalText( CircleRefusal refusal );

} // namespace CircleRefusalWords

#endif // MM_CIRCLEREFUSALWORDS_H
