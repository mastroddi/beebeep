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


#ifndef MM_SCREENSHARECODEC_H
#define MM_SCREENSHARECODEC_H

#include <QtGlobal>

/**
 * @brief How an Image operation's bytes are encoded. Explicit values, on the wire; append-only, sentinel.
 *
 * Every viewer decodes the first three from its first version (QtGui and
 * QtCore have them everywhere, phones included); a later one is sent only
 * to a viewer whose Ready names it in its codec mask -- WebP, whose image
 * plugin a build may lack, is named only when this one reads it at run
 * time (ScreenShareImageCodec::decodableCodecs()).
 */
enum class ScreenShareCodec : quint8
{
  Jpeg = 0,        /**< A JPEG file's bytes (QImageReader): photographs, moving areas. */
  Png = 1,         /**< A PNG file's bytes: lossless, few colours. */
  IndexedZlib = 2, /**< quint16 palette size (1-256), that many quint32 ARGB, then the pixels' palette indices -- one byte each, row by row -- through qCompress(): lossless, few colours, cheap. */
  Webp = 3,        /**< A WebP file's bytes (QImageReader "webp"), lossless or lossy: drawn tiles of many colours lossless, photographs and films lossy. */
  NumCodecs        /**< Sentinel one past the last real codec -- range check only, never sent. */
};

/** @brief The bit of codec in a Ready's codec mask. */
[[nodiscard]] constexpr quint32 screenShareCodecBit( ScreenShareCodec codec ) noexcept
{
  return quint32( 1 ) << static_cast<quint8>( codec );
}

#endif // MM_SCREENSHARECODEC_H
