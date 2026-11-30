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

#ifndef MM_AVATARIMAGEPREPARER_H
#define MM_AVATARIMAGEPREPARER_H

#include <QByteArray>
#include <QImage>
#include <QString>

/**
 * @namespace AvatarImagePreparer
 * @brief Turns a user-picked picture into the avatar PNG bytes Core accepts: any readable format, EXIF orientation applied, downscaled to at most 512x512, PNG-encoded.
 *
 * **Deliberately in the GUI, not in core**: core only checks ready PNG
 * bytes (PngImage) and never decodes, so a headless node needs no image
 * decoder. AppController, ChatListModel and -- through
 * ConsoleServer::setAvatarPreparer() -- the GUI executable's console all
 * prepare pictures here first. Only downscales, preserving aspect ratio:
 * an oversized-file safety net, never a square crop -- the window's crop
 * screen (AvatarCropper) cuts the square before it comes here.
 */
namespace AvatarImagePreparer
{

/**
 * @brief Reads file_path (orientation from EXIF applied) and returns it as avatar PNG bytes.
 * @param file_path Local path to an image file in any format Qt can read.
 * @return The PNG bytes, or empty if the file could not be read as an image.
 */
[[nodiscard]] QByteArray pngFromFile( const QString& file_path );

/**
 * @brief Returns image, downscaled to at most PngImage::c_maxAvatarDimension on each side, as PNG bytes.
 * @return The PNG bytes, or empty for a null image.
 */
[[nodiscard]] QByteArray pngFromImage( const QImage& image );

} // namespace AvatarImagePreparer

#endif // MM_AVATARIMAGEPREPARER_H
