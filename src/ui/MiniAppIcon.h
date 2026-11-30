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

#ifndef MM_MINIAPPICON_H
#define MM_MINIAPPICON_H

#include <QByteArray>
#include <QImage>

/**
 * @namespace MiniAppIcon
 * @brief A Mini App's icon as BeeBEEP shows it everywhere: the bundle's PNG of 256 x 256, scaled and clipped to a nearly square rounded square.
 *
 * **One function draws it**, for the Apps tab, the Play menu, the
 * session's bar, a notification and a game's window: the author draws
 * full-bleed and BeeBEEP applies the shape, so no author can get it wrong
 * and every place shows the same one. The corner is a small share of the
 * side (c_cornerShare): nearly a square, as a window's icon is.
 *
 * **Decoded here, never in core**: core checks the icon's SHA-256 against
 * the signed manifest and its PNG header (256 x 256, at most 24 KB) without
 * decoding it, and keeps its bytes; the interface, which decodes images
 * anyway, decodes them here.
 */
namespace MiniAppIcon
{

/** @brief The side of the icon a bundle carries, in pixels. */
constexpr int c_side = 256;

/** @brief The corner's radius as a share of the side: small, so that the icon reads as nearly a square. */
constexpr double c_cornerShare = 0.06;

/** @brief image scaled to size x size and clipped to the rounded square, antialiased; the corners transparent. A null image for a null image or a size below 1. */
[[nodiscard]] QImage rendered( const QImage& image, int size );

/** @brief The PNG bytes core kept for a bundle, decoded and rendered(); a null image when they are no PNG of c_side x c_side. */
[[nodiscard]] QImage fromPng( const QByteArray& png, int size );

} // namespace MiniAppIcon

#endif // MM_MINIAPPICON_H
