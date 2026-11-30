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

#ifndef MM_CJKFALLBACKFONTS_H
#define MM_CJKFALLBACKFONTS_H

#include <QLocale>
#include <QString>
#include <QStringList>

/**
 * @namespace CjkFallbackFonts
 * @brief Which font draws Han characters (Chinese, and Japanese kanji) the interface's font lacks, and installing it.
 *
 * On Windows, Segoe UI has no Han character, and Qt's own fallback for it
 * takes MS UI Gothic -- a Japanese font, so Japanese glyph shapes -- and
 * SimSun for the simplified characters MS UI Gothic lacks: two fonts in one
 * Chinese word, the SimSun ones drawn lighter. Neither the default QLocale
 * nor the loaded translation changes that choice; an application fallback
 * for the Han script does.
 *
 * **The language shown first**, then the system's preferred interface
 * languages (the first Chinese, Japanese or Korean one), else Simplified
 * Chinese: a Chinese message reaches an English interface too.
 * hanFamily() decides; install() applies it once, at start, before any
 * text is laid out -- the language changes only at a restart, and Qt
 * keeps a font already resolved on its old fallback.
 *
 * **Deliberately not Hangul**: Windows already draws Korean with Malgun
 * Gothic, the Korean font, with no fallback of ours.
 *
 * **Deliberately stateless functions** (the EmojiFont shape): the font
 * database is already the process-wide state.
 */
namespace CjkFallbackFonts
{

/** @brief Simplified Chinese's Windows interface font: also the choice when nothing says another. */
inline constexpr const char* c_simplifiedChinese = "Microsoft YaHei UI";
/** @brief Traditional Chinese's (Taiwan, Hong Kong, Macao, or the traditional script). */
inline constexpr const char* c_traditionalChinese = "Microsoft JhengHei UI";
/** @brief Japanese's. */
inline constexpr const char* c_japanese = "Yu Gothic UI";
/** @brief Korean's: its Hanja too. */
inline constexpr const char* c_korean = "Malgun Gothic";

/**
 * @brief The family for Han characters on Windows.
 *
 * @param shown The language the interface is shown in.
 * @param system_ui_languages The system's preferred interface languages, first preferred first (QLocale::system().uiLanguages()).
 * @return The first of shown and system_ui_languages that is Chinese, Japanese or Korean decides; c_simplifiedChinese when none is.
 */
[[nodiscard]] QString hanFamily( const QLocale& shown, const QStringList& system_ui_languages );

/** @brief Makes family the application's only fallback for the Han script: before any text is laid out. */
void install( const QString& family );

}

#endif // MM_CJKFALLBACKFONTS_H
