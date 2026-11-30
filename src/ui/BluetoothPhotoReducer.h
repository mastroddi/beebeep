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

#ifndef MM_BLUETOOTHPHOTOREDUCER_H
#define MM_BLUETOOTHPHOTOREDUCER_H

#include <QByteArray>
#include <QString>

/**
 * @namespace BluetoothPhotoReducer
 * @brief Makes the smaller copy of a picture that crosses a Bluetooth link: orientation applied, transparency on white, scaled down, WebP at the highest quality that fits the byte budget.
 *
 * Core decides (SmartAttachmentQuality: whether, and the sides and the
 * bytes); this makes the pixels. **Deliberately in the GUI, not in
 * core**, as AvatarImagePreparer: core links no image decoder.
 *
 * **WebP**: the format that takes the fewest bytes for the same look,
 * some 25-35% fewer than JPEG, and one every BeeBEEP reads. **The quality
 * goes down step by step** from c_firstQuality to c_lowestQuality, the
 * first that fits kept; none fitting at the longest side, the smallest
 * side is tried the same way; none fitting there either, the smallest
 * copy made goes all the same -- far below the original, it crosses in
 * seconds where the original would wait for a network. **Scaled while
 * decoding** (QImageReader::setScaledSize()): a 12-megapixel photo is
 * never decoded whole. A Live Photo or a motion photo comes out as its
 * still: the reader decodes the image alone. Blocking, file I/O and
 * encoding: run it off the GUI thread.
 */
namespace BluetoothPhotoReducer
{

/** The first quality tried: no visible loss on a phone's screen. */
inline constexpr int c_firstQuality = 80;

/** Each step down: eight tries at most per side. */
inline constexpr int c_qualityStep = 10;

/** The lowest quality tried: soft, still a photo. */
inline constexpr int c_lowestQuality = 10;

/**
 * @brief The reduced copy of file_path, as WebP bytes in memory -- never written to disk: it goes into the vault.
 * @param file_path The picture the person chose, in any format this device reads.
 * @param longest_side Scaled down to this longest side, never up.
 * @param smallest_side Scaled down to this one when nothing fits at longest_side; at or above it, not tried.
 * @param target_bytes The byte budget.
 * @return The WebP bytes; empty when file_path could not be read as a picture or this device has no WebP writer.
 */
[[nodiscard]] QByteArray reduce( const QString& file_path, int longest_side, int smallest_side, qint64 target_bytes );

} // namespace BluetoothPhotoReducer

#endif // MM_BLUETOOTHPHOTOREDUCER_H
