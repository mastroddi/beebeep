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

#ifndef MM_PNGIMAGE_H
#define MM_PNGIMAGE_H

#include <QByteArray>
#include <QSize>

/**
 * @namespace PngImage
 * @brief Checks PNG bytes -- signature, `IHDR` dimensions, size -- without ever decoding them.
 *
 * **Deliberately no decoding in core**: avatars travel,
 * persist and hash as the PNG bytes they arrived as. A relay forwards images
 * it never shows, and not decoding network input removes the
 * decompression-bomb surface from core entirely: the GUI decodes only images
 * whose `IHDR` this namespace already bounded.
 */
namespace PngImage
{

/** @brief The largest width or height an avatar may have, in pixels. */
constexpr int c_maxAvatarDimension = 512;

/**
 * @brief The largest avatar PNG accepted, in bytes: 2 MiB.
 *
 * A 512x512 RGBA image is about 1 MiB even stored uncompressed; the margin
 * covers ancillary chunks a peer's encoder may add, and it still fits one
 * network frame with room to spare (FrameLimits::c_maxFrameBytes).
 */
constexpr qsizetype c_maxAvatarBytes = 2 * 1024 * 1024;

/**
 * @brief Returns the width and height in bytes' `IHDR` chunk.
 * @param bytes Candidate PNG bytes.
 * @return An invalid QSize unless bytes start with the PNG signature followed by a well-formed `IHDR` with non-zero dimensions.
 */
[[nodiscard]] QSize dimensions( const QByteArray& bytes );

/**
 * @brief True if bytes is a PNG an avatar may be: valid `IHDR`, both dimensions within c_maxAvatarDimension, at most c_maxAvatarBytes.
 */
[[nodiscard]] bool isAcceptableAvatar( const QByteArray& bytes );

/**
 * @brief Returns bytes from its start through the end of its `IEND` chunk, dropping anything that follows.
 * @param bytes PNG bytes that may carry trailing data (e.g. the rest of a serialized container).
 * @return The PNG alone, or an empty QByteArray if no `IEND` chunk is found.
 */
[[nodiscard]] QByteArray untilEnd( const QByteArray& bytes );

} // namespace PngImage

#endif // MM_PNGIMAGE_H
