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

#ifndef MM_ATTACHMENTTHUMBNAILMAKER_H
#define MM_ATTACHMENTTHUMBNAILMAKER_H

#include <QByteArray>
#include <QString>

/**
 * @namespace AttachmentThumbnailMaker
 * @brief Turns a picture attachment's file, or its bytes, into the small thumbnail a chat keeps for good: EXIF orientation applied, longest side at most c_longestSide, JPEG (PNG when the picture has transparency).
 *
 * **Deliberately in the GUI, not in core**, as AvatarImagePreparer: core
 * links no image decoder and stores the bytes as they come
 * (Core::storeAttachmentThumbnail()). **Scaled while decoding**
 * (QImageReader::setScaledSize()): a phone's 12-megapixel photo is never
 * decoded whole for a 300-pixel picture. Blocking, file I/O and decoding:
 * ChatMessageListModel runs it off the GUI thread.
 */
namespace AttachmentThumbnailMaker
{

/** The thumbnail's longest side, in pixels: about twice the bubble's preview, enough on a high-density screen. */
inline constexpr int c_longestSide = 300;

/** JPEG quality of a thumbnail: a few kilobytes, no visible blocks at that size. */
inline constexpr int c_jpegQuality = 80;

/**
 * @brief Reads file_path as a picture and returns its thumbnail's encoded bytes.
 * @param file_path Local path to an image file in any format Qt can read.
 * @return JPEG bytes (PNG for a picture with an alpha channel); empty if the file could not be read as a picture.
 */
[[nodiscard]] QByteArray fromFile( const QString& file_path );

/**
 * @brief As fromFile(), from a picture held in memory: a file BeeBEEP made, thumbnailed as it is sent.
 * @param picture_bytes The encoded picture, in any format Qt can read.
 * @return As fromFile().
 */
[[nodiscard]] QByteArray fromBytes( const QByteArray& picture_bytes );

} // namespace AttachmentThumbnailMaker

#endif // MM_ATTACHMENTTHUMBNAILMAKER_H
