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

#ifndef MM_EMOJIFONT_H
#define MM_EMOJIFONT_H

#include <QLatin1StringView>
#include <QString>

/**
 * @namespace EmojiFont
 * @brief Makes a bundled color-emoji font the application-wide emoji font.
 *
 * Qt (6.9+) detects emoji sequences in every text layout -- ZWJ sequences,
 * skin tones, flags, variation selectors -- and draws only those with the
 * application emoji font, so ordinary text keeps the system font and the
 * digits, `#` and `*` an emoji font also carries (keycap bases) are never
 * taken from it. One call before the QML engine loads covers every Text,
 * TextArea and Label, the compose field included.
 *
 * **Deliberately QFontDatabase::addApplicationEmojiFontFamily(), not a
 * font family list on each Text**: putting the emoji family first in a
 * Text's families would draw plain digits with it, putting it after the
 * system font would let the system font's monochrome glyphs (e.g. U+2665)
 * win over emoji presentation. Only Qt's own segmenter gets both right.
 *
 * **Deliberately stateless functions** (the Avatar shape): the font
 * database is already the process-wide state, nothing here needs its own.
 */
namespace EmojiFont
{

/**
 * @brief The bundled font's family: Noto Color Emoji under a name of its own.
 *
 * **Deliberately not "Noto Color Emoji"**: an application font added before
 * Qt first fills its system font database loses to a system file of the
 * same family, so where the system has an older Noto Color Emoji (Ubuntu's
 * package) every newer emoji would draw in pieces. A family no system file
 * has cannot be shadowed.
 */
inline constexpr QLatin1StringView c_bundledFamily{ "BeeBEEP Noto Color Emoji" };

/** @brief The bundled font in the application's resources, where the build embeds one. */
inline constexpr QLatin1StringView c_bundledFile{ ":/fonts/BeeBEEPNotoColorEmoji.ttf" };

/** @brief The name About gives the bundled font: its authors', whatever its family is called here. */
inline constexpr QLatin1StringView c_bundledCreditName{ "Noto Color Emoji" };

/**
 * @brief Registers font_file_path as an application font and makes its family the preferred emoji font.
 *
 * @param font_file_path A local path or a ":/" resource path to a TrueType/OpenType color-emoji font.
 * @return The installed font family, or an empty string (logged) when the file is missing or not a font; the emoji font list is left untouched then.
 */
[[nodiscard]] QString install( const QString& font_file_path );

}

#endif // MM_EMOJIFONT_H
