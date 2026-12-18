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

#ifndef MM_AVATAR_H
#define MM_AVATAR_H

#include <QImage>
#include <QString>

class QFont;
class QSize;

/**
 * @namespace Avatar
 * @brief Renders a placeholder identicon or clips an existing image to create an avatar.
 *
 * Mirrors the legacy codebase's own Avatar::create(): a
 * pure UI-rendering utility, computed fresh on demand from data the caller
 * already has -- never touching the domain model, never cached.
 *
 * **Reshaped as stateless functions**: nothing here needs to survive between calls,
 * so there is no state to get out of sync and nothing to construct before use.
 *
 * **QImage, not QPixmap**: QPixmap needs a live windowing/graphics backend,
 * which makes it awkward to construct off the GUI thread or exercise in a
 * headless test suite; QImage has neither restriction and converts to
 * QPixmap trivially wherever one is actually needed for painting.
 */
namespace Avatar
{

/**
 * @brief Specifies the background shape of the generated avatar.
 */
enum class Shape
{
  Round,
  Square,
  SquareRounded
};

/**
 * @brief Renders initials on a colored shape, sized to fill size exactly.
 *
 * The text is initials( display_name, take_two_letters ). **Nothing to
 * draw leaves a plain colored shape**: a name with no letter or digit, or
 * initials no installed font can draw (a kanji on a desktop with no CJK
 * font), never shows a "?" or an empty glyph box -- the user can pick a
 * picture instead.
 *
 * @param display_name Whatever name is available right now; only its letters/digits matter.
 * @param background_color_hex A color string accepted by QColor's constructor (e.g. "#FF8040"), or empty/invalid for the neutral fallback.
 * @param size Target image size in pixels; a null/empty size returns a null QImage.
 * @param take_two_letters If true, forces single-word names to use 2 letters (Titlecase, e.g. "Ma").
 * @param shape The shape of the background (Round by default, Square, or SquareRounded).
 * @return A non-null, size-shaped QImage::Format_ARGB32_Premultiplied image, transparent outside the shape.
 */
[[nodiscard]] QImage generate( const QString& display_name,
                               const QString& background_color_hex,
                               const QSize& size,
                               bool take_two_letters = false,
                               Shape shape = Shape::Round );

/**
 * @brief Renders a group's placeholder: the people glyph on its coloured shape, where a person's has initials.
 *
 * **A group is told from a person at a glance**: a group with no picture of
 * its own never shows letters, which read as a person's. The glyph is
 * drawn in the pen initials would take on that colour (black or white,
 * whichever contrasts more), so it reads on every colour and is the same in
 * a light and a dark theme, as the colour is.
 *
 * @param background_color_hex As generate()'s.
 * @param size Target image size in pixels; a null/empty size returns a null QImage.
 * @param shape The shape of the background.
 * @return A size-shaped QImage::Format_ARGB32_Premultiplied image, transparent outside the shape.
 */
[[nodiscard]] QImage generateGroup( const QString& background_color_hex, const QSize& size, Shape shape = Shape::Round );

/**
 * @brief The initials a generated avatar draws for display_name.
 *
 * Whole visible characters (grapheme clusters), never a lone UTF-16 unit,
 * so a letter outside the BMP or one carrying combining marks stays
 * intact. Words are split on whitespace; in each, the first visible
 * character that is a letter or a digit counts (so "🐝Anna" gives "A").
 * Two or more such words give the first two, uppercased; a single word
 * gives its first one, or with take_two_letters its first two (second
 * lowercased).
 * @return The initials; empty if display_name has no letter or digit at all.
 */
[[nodiscard]] QString initials( const QString& display_name, bool take_two_letters = false );

/**
 * @brief True if every glyph of text can be drawn with font or one of Qt's fallback fonts -- none comes out as the empty "missing glyph" box.
 */
[[nodiscard]] bool isDrawable( const QString& text, const QFont& font );

/**
 * @brief Creates a shaped avatar from an existing image by scaling and center-cropping it.
 *
 * Scales source_image while preserving aspect ratio to cover the target area, crops it at center,
 * and clips it to the specified shape mask.
 *
 * @param source_image The input image/photo to convert into an avatar.
 * @param size Target image size in pixels; a null/empty size or null source returns a null QImage.
 * @param shape The target shape mask (Round by default, Square, or SquareRounded).
 * @return A size-shaped QImage::Format_ARGB32_Premultiplied image, transparent outside the shape mask.
 */
[[nodiscard]] QImage generate( const QImage& source_image,
                               const QSize& size,
                               Shape shape = Shape::Round );

} // namespace Avatar

#endif // MM_AVATAR_H
