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

#ifndef MM_COLORPALETTE_H
#define MM_COLORPALETTE_H

#include <QStringList>
#include <QUuid>

/**
 * @namespace ColorPalette
 * @brief A fixed, curated set of hex colors for UserProfile::color(), each guaranteed legible on both a light and a dark surrounding UI.
 *
 * Mirrors the legacy codebase's own ColorManager,
 * which handed a user a random color from a fixed list at first contact so
 * their avatar stayed visually recognizable (same color, same initials)
 * across every future session -- but deliberately reshaped as free,
 * stateless functions instead of a mutable-pool singleton
 * (ColorManager::instance()/close(), m_unselectedColors): every call here
 * takes whatever "already in use" state it needs as a parameter and returns
 * a value, never touching hidden shared state, consistent with this
 * codebase's own "no singletons" rule.
 *
 * **The old palette's 88 colors were re-curated, not ported verbatim.**
 * Nothing in the legacy codebase ever checked a color against more than one
 * background at once, so it freely mixed near-black tones (e.g.
 * "#202020") and near-white pastels (e.g. "#FFC0FF") that vanish against
 * a dark-mode or light-mode surrounding UI respectively. Every entry in
 * all() is checked by ColorContrast::isVisibleOnBothBackgrounds() (a test
 * re-verifies this for the whole list so a future edit can't silently add
 * a color that fails it): roughly half the original palette survived that
 * filter, topped back up to well over 100 with newly generated colors
 * chosen for both even hue coverage and visual distinctness from every
 * color already kept.
 *
 * No attempt is made to avoid a color collision between two peers who have
 * never actually met -- that can never be coordinated in a serverless P2P
 * mesh anyway, and the legacy codebase itself never tried; pickUnused() only
 * ever avoids a collision within the colors this instance already knows
 * about.
 */
namespace ColorPalette
{

/**
 * @brief Returns the full curated list of available hex color strings (e.g. "#C08040").
 *
 * Every entry satisfies ColorContrast::isVisibleOnBothBackgrounds() (src/ui). The list is fixed at
 * compile time; ordering is not meaningful and must not be relied upon.
 */
[[nodiscard]] const QStringList& all();

/**
 * @brief Returns the welcome's row of swatches: six colours of all(), one per hue, in the order shown.
 *
 * **Deliberately a few, one tap each**:
 * the whole palette is the profile editor's own screen; a newcomer gets a
 * row, every one a colour others can be shown. **Six, not eight**: each
 * swatch keeps the platform's touch target (48 on Android), and six are
 * what one row holds on a 360-pixel phone.
 */
[[nodiscard]] const QStringList& swatches();

/**
 * @brief Returns one of swatches() at random: a first start's own colour.
 *
 * **Deliberately among the welcome's six**: the colour
 * the welcome shows is then always one of its swatches, ringed, never a
 * colour the row cannot show.
 */
[[nodiscard]] QString pickSwatch();

/**
 * @brief Returns a color from all(), preferring one not already present in used_colors.
 *
 * @param used_colors Colors already assigned to other known users, so the
 * result stands out from them at a glance; matched case-insensitively.
 * Falls back to a random color from the full palette (a collision is
 * unavoidable, not an error) once used_colors covers every entry in all().
 * @return A non-empty hex color string, always a member of all().
 */
[[nodiscard]] QString pickUnused( const QStringList& used_colors = {} );

/**
 * @brief Returns the color of all() that uuid folds to -- the same on every platform and run.
 *
 * For a user known only by a uuid (a group member never met, minted with
 * TextRules::fallbackName()), so two of them look different and each
 * looks the same wherever it shows. Folded from the uuid's RFC 4122
 * bytes, as the fallback name is, never qHash(), which seeds itself.
 */
[[nodiscard]] QString forUuid( const QUuid& uuid );

/** @brief The grey a BeeBEEP 5.x user without a color of their own was shown in, and saved with, up to 5.99.3. */
inline constexpr char c_middleGrey[] = "#808080";

/** @brief Whether a "#rrggbb" color is a grey; false for any other text. */
[[nodiscard]] bool isGrey( const QString& color );

/**
 * @brief forUuid(), but never a grey: an avatar with no color reads as one of somebody offline.
 *
 * forUuid()'s own color whenever it is not a grey; otherwise the same
 * fold picks among the others, once -- **no second try**, so it always ends.
 */
[[nodiscard]] QString neverGreyForUuid( const QUuid& uuid );

} // namespace ColorPalette

#endif // MM_COLORPALETTE_H
