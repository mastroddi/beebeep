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

#ifndef MM_CHATARCHIVEMARKUP_H
#define MM_CHATARCHIVEMARKUP_H

#include <QLatin1StringView>

/**
 * @brief The vocabulary of an archive's HTML beyond plain rich text: the placeholders the viewer fills and the URLs it serves.
 *
 * An archived entry is stored once, for every theme: what depends on the
 * theme is a placeholder, filled when the entry is shown. **Deliberately
 * text placeholders inside attribute values**, never in the text itself:
 * the import escapes every `{` of the old text (`&#123;`), so a placeholder
 * can only be one the import wrote.
 */
namespace ChatArchiveMarkup
{

/** @brief The colour of dates and system lines: the theme's secondary text colour. */
inline constexpr QLatin1StringView c_metaColor( "{META}" );

/** @brief The colour our own icons are drawn in, URL-encoded into `image://icon/<name>/<colour>`. */
inline constexpr QLatin1StringView c_iconColor( "{ICON}" );

/** @brief The height a thumbnail is shown at, in pixels. */
inline constexpr QLatin1StringView c_thumbnailHeight( "{THUMB}" );

/** @brief Opens a colour the old client chose (a name, a text colour): `{C:rrggbb}`, adjusted to the theme's contrast. */
inline constexpr QLatin1StringView c_colorPrefix( "{C:" );
inline constexpr QLatin1StringView c_colorSuffix( "}" );

/** @brief An archived thumbnail: `image://archive/<sha-256 hex>`. */
inline constexpr QLatin1StringView c_imageUrlPrefix( "image://archive/" );

/** @brief One of our own icons: `image://icon/<name>/<colour>`. */
inline constexpr QLatin1StringView c_iconUrlPrefix( "image://icon/" );

/** @brief An archived voice message: `archive-voice:<sha-256 hex>`, played from `beecache.db`. */
inline constexpr QLatin1StringView c_voiceScheme( "archive-voice" );

} // namespace ChatArchiveMarkup

#endif // MM_CHATARCHIVEMARKUP_H
