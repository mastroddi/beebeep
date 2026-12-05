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

#ifndef MM_SAFEPICTUREREADER_H
#define MM_SAFEPICTUREREADER_H

#include <QByteArray>
#include <QImage>

class QImageReader;

/**
 * @brief The one way BeeBEEP decodes a picture: only a raster format, told by the picture's own bytes.
 *
 * Every QImageReader of a file or bytes BeeBEEP did not draw itself goes
 * through prepare() before its first read, and every QImage::fromData()
 * becomes fromData(); a picture of any other format reads as nothing,
 * as a file that is not a picture.
 *
 * **Deliberately an allow-list of raster formats**: Qt picks a reader by
 * the content when none is set, and its SVG reader follows an `<image>`
 * that names another file. On Windows a name like `\\host\share\x.png`
 * or `//host/share/x.png` is opened over the network, and Windows signs
 * in to that host with the account's credentials: a picture that is
 * only shown -- a thumbnail -- would hand them out. A raster format
 * names nothing outside its own bytes; a reader added to Qt later is
 * refused until it is named here.
 *
 * **Deliberately the bytes' format, not the file's name**: the picture
 * that does harm is an SVG named `.jpg`.
 *
 * **The allocation limit is Qt's own**: QImageReader refuses a picture
 * whose decoded image would pass it, the guard against a picture that is
 * small on disk and huge once decoded; nothing here changes it.
 */
namespace SafePictureReader
{

/** @return True when a QImageReader format name ("jpeg", "png", ...) is one BeeBEEP decodes. */
[[nodiscard]] bool isAllowedFormat( const QByteArray& format );

/** @return True when a MIME type ("image/jpeg", ...) is one of the raster formats: a picture, not a file -- whether or not this computer has its reader. */
[[nodiscard]] bool isAllowedMimeType( const QByteArray& mime_type );

/**
 * @brief Readies a reader made on a file or a device: sniffs the format from its bytes and allows only a raster one.
 * @param reader A reader with its file or device set and no read made yet.
 * @return True when the picture may be read: its format is then set and fixed. False otherwise: the reader then reads nothing.
 */
bool prepare( QImageReader& reader );

/** @brief QImage::fromData() through prepare(): a null image for a format not allowed. */
[[nodiscard]] QImage fromData( const QByteArray& bytes );

} // namespace SafePictureReader

#endif // MM_SAFEPICTUREREADER_H
