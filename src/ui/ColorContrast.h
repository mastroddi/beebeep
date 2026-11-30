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

#ifndef MM_COLORCONTRAST_H
#define MM_COLORCONTRAST_H

#include <QColor>
#include <QString>

/**
 * @namespace ColorContrast
 * @brief WCAG relative luminance and contrast ratio, for choosing legible colors on screen.
 *
 * **Deliberately in the GUI, not next to ColorPalette in core**: it is about
 * how a color looks on a display, and keeping it here is what lets core
 * build without Qt Gui (QColor). The tests re-check every ColorPalette::all()
 * entry against isVisibleOnBothBackgrounds(), so a future edit of the
 * palette cannot silently add an illegible color.
 */
namespace ColorContrast
{

/**
 * @brief Minimum WCAG contrast ratio against pure black and pure white, independently, for isVisibleOnBothBackgrounds().
 *
 * 4.5:1 (WCAG AA for text) is unreachable against both endpoints at once by
 * any single color; 2.3 keeps a wide, still-vivid palette while dropping the
 * near-black/near-white extremes that actually vanish in practice.
 */
constexpr double c_minContrastRatio = 2.3;

/** @brief The WCAG relative luminance of color, from 0.0 (black) to 1.0 (white). */
[[nodiscard]] double relativeLuminance( const QColor& color );

/** @brief The WCAG contrast ratio between two relative luminances, from 1.0 to 21.0, whichever order they come in. */
[[nodiscard]] double contrastRatio( double luminance_a, double luminance_b );

/**
 * @brief Checks whether hex_color has enough contrast against both pure black and pure white to stay legible as an avatar background on either.
 * @param hex_color A color string accepted by QColor's constructor (e.g. "#FF8040"); an invalid/malformed string always returns false.
 */
[[nodiscard]] bool isVisibleOnBothBackgrounds( const QString& hex_color );

/** @brief WCAG AA for normal text: the ratio a text colour must reach against its background. */
constexpr double c_minTextContrastRatio = 4.5;

/**
 * @brief color as it stays legible as text on background: unchanged when it already reaches min_ratio, otherwise only its lightness moved.
 *
 * **Hue and saturation kept, lightness moved by the smallest step that
 * reaches min_ratio** -- darker on a light background, lighter on a dark
 * one -- so a name keeps the colour its person was known by. Rejected:
 * `Qt.lighter()`/`darker()` by a fixed factor, which turns a pink almost
 * white on a dark theme and still fails on a light one. When no lightness
 * reaches the ratio (an extreme min_ratio) the end of the range is
 * returned: black or white.
 */
[[nodiscard]] QColor legibleOn( const QColor& color, const QColor& background, double min_ratio = c_minTextContrastRatio );

} // namespace ColorContrast

#endif // MM_COLORCONTRAST_H
