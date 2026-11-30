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

#ifndef MM_PRESETMESSAGEREFUSALWORDS_H
#define MM_PRESETMESSAGEREFUSALWORDS_H

#include "PresetMessageRefusal.h"

#include <QString>

/**
 * @namespace PresetMessageRefusalWords
 * @brief Each PresetMessageRefusal's word (the console's `code`) and its text (the console's `error`).
 *
 * **English, not translated**: the text is for a program and its log; a
 * screen that shows a reason to a person says it in its own translated
 * words, chosen by the value.
 */
namespace PresetMessageRefusalWords
{

/** @brief The refusal's word, e.g. "presetMessageEmptyText" -- every one names preset messages, apart from the other tables' codes; empty for None and NumPresetMessageRefusals. */
[[nodiscard]] QString refusalWord( PresetMessageRefusal refusal );

/** @brief The refusal's text, e.g. "the text is empty"; empty for None and NumPresetMessageRefusals. */
[[nodiscard]] QString refusalText( PresetMessageRefusal refusal );

} // namespace PresetMessageRefusalWords

#endif // MM_PRESETMESSAGEREFUSALWORDS_H
