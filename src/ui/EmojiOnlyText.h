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

#ifndef MM_EMOJIONLYTEXT_H
#define MM_EMOJIONLYTEXT_H

#include <QStringView>

class EmojiCatalog;

/**
 * @namespace EmojiOnlyText
 * @brief Whether a text is made only of emoji, and how many: what makes a chat message's emoji larger.
 */
namespace EmojiOnlyText
{

/** @brief The count past which every text counts as this many: the size stops changing there. */
constexpr int c_maxCounted = 5;

/**
 * @brief Past this many UTF-16 units a text is never emoji only: a long paste is not scanned on every repaint.
 *
 * Far above the longest emoji text a person sends to be seen large.
 */
constexpr qsizetype c_maxScannedUnits = 1024;

/**
 * @brief How many emoji text holds, 0 when it is not emoji only.
 *
 * Split by grapheme cluster (a flag, a skin tone, a keycap, a ZWJ family
 * is one), each tested by EmojiCatalog::isEmojiCluster(); whitespace
 * between and around them is ignored. Capped at c_maxCounted.
 * @param text The message's text.
 * @param catalog The catalog that says what is an emoji.
 * @return 1 to c_maxCounted, or 0 for an empty text, one with anything but emoji and whitespace, or one longer than c_maxScannedUnits.
 */
[[nodiscard]] int count( QStringView text, const EmojiCatalog& catalog );

} // namespace EmojiOnlyText

#endif // MM_EMOJIONLYTEXT_H
