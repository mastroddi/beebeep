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

#ifndef MM_PICTURECONVERTER_H
#define MM_PICTURECONVERTER_H

#include <QByteArray>
#include <QString>

/**
 * @namespace PictureConverter
 * @brief Makes the copy of a picture that a recipient can read: WebP at full size and high quality, orientation applied, transparency kept.
 *
 * Core decides (SmartAttachmentQuality: a recipient's list lacks the
 * type, a HEIC from an iPhone to an Android); this makes the pixels.
 * **Deliberately in the GUI, not in core**, as BluetoothPhotoReducer:
 * core links no image decoder. **WebP**: every BeeBEEP reads it, it keeps
 * an alpha channel, and at c_quality it looks as the original at fewer
 * bytes than a JPEG. **Full size**: the person sent a picture, not a
 * thumbnail; only the Bluetooth reduction scales. A Live Photo or a motion
 * photo comes out as its still. Blocking, file I/O and encoding: run it
 * off the GUI thread.
 */
namespace PictureConverter
{

/** The WebP quality: no visible loss, as the person chose to send the original. */
inline constexpr int c_quality = 90;

/**
 * @brief The WebP copy of file_path, as bytes in memory -- never written to disk: it goes into the vault, named as the original with ".webp" (IMG_1234.HEIC -> IMG_1234.webp).
 * @param file_path The picture the person chose, in a format this device reads.
 * @return The WebP bytes; empty when file_path could not be read as a picture or this device has no WebP writer.
 */
[[nodiscard]] QByteArray toWebp( const QString& file_path );

} // namespace PictureConverter

#endif // MM_PICTURECONVERTER_H
