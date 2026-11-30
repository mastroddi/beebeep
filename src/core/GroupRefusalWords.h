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



#ifndef MM_GROUPREFUSALWORDS_H
#define MM_GROUPREFUSALWORDS_H

#include "GroupRefusal.h"

#include <QString>

/**
 * @namespace GroupRefusalWords
 * @brief Each GroupRefusal's word (the console's `code`) and its text (the console's `error`).
 *
 * **English, not translated**: the text is for a program and its log; a
 * screen that shows a reason to a person says it in its own translated
 * words, chosen by the value.
 */
namespace GroupRefusalWords
{

/** @brief The refusal's word, e.g. "notAnAdmin"; empty for None and NumGroupRefusals. */
[[nodiscard]] QString refusalWord( GroupRefusal refusal );

/** @brief The refusal's text, e.g. "the local user is not an admin of this group"; empty for None and NumGroupRefusals. */
[[nodiscard]] QString refusalText( GroupRefusal refusal );

} // namespace GroupRefusalWords

#endif // MM_GROUPREFUSALWORDS_H
