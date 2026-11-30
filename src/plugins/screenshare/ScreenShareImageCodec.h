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


#ifndef MM_SCREENSHAREIMAGECODEC_H
#define MM_SCREENSHAREIMAGECODEC_H

#include "ScreenShareCodec.h"

#include <QByteArray>
#include <QImage>
#include <QSize>

/**
 * @class ScreenShareImageCodec
 * @brief Encodes a tile for an Image operation and decodes one back: JPEG, PNG and WebP through Qt's image I/O, the indexed format by hand.
 *
 * Both sides use it, so the bytes of each codec are defined in one place.
 * Every decoded image is `QImage::Format_RGB32`, the canvas's format.
 * **WebP** comes from Qt's image plugin (qtimageformats), which a build may
 * lack: decodableCodecs() and encodableCodecs() name it only when the
 * plugin answers at run time, so neither side ever counts on it blindly.
 * **The indexed format** (ScreenShareCodec::IndexedZlib): a `quint16`
 * palette size (1-256), that many `quint32` 0xAARRGGBB, then one palette
 * index per pixel, row by row, through `qCompress()` (zlib level 1 -- the
 * LAN default NX found right) -- all big-endian.
 */
class ScreenShareImageCodec
{
public:
  /** @brief The zlib level of the indexed format: fast, nearly as small as the best on screen content. */
  static constexpr int c_indexedCompressionLevel = 1;
  /** @brief The WebP quality that Qt's writer turns into WebP lossless: the exact pixels. */
  static constexpr int c_webpLossless = 100;

  /** @brief The codecs this build reads: JPEG, PNG and the indexed format always, WebP when Qt's image plugin reads "webp" -- what a viewer's Ready announces. */
  [[nodiscard]] static quint32 decodableCodecs();
  /** @brief The codecs this build writes, by the same rule: what a sharer may send. */
  [[nodiscard]] static quint32 encodableCodecs();

  /**
   * @brief Decodes an Image operation's bytes.
   * @param codec How the bytes were encoded; one this build cannot read is a failure.
   * @param bytes The operation's image bytes, untrusted.
   * @param expected The operation's rect size: an image of another size is a failure.
   * @return The tile in Format_RGB32; a null image on any failure.
   */
  [[nodiscard]] static QImage decode( ScreenShareCodec codec, const QByteArray& bytes, const QSize& expected );

  /** @brief A JPEG file at quality (10-100): Qt's writer picks 4:2:0 up to 90, 4:4:4 from 91. */
  [[nodiscard]] static QByteArray encodeJpeg( const QImage& image, int quality );
  /** @brief A PNG file, at a low compression level: the screen's flat areas compress anyway. */
  [[nodiscard]] static QByteArray encodePng( const QImage& image );
  /** @brief A WebP file at quality (10-100): lossless at c_webpLossless, lossy below it; empty when this build cannot write WebP. */
  [[nodiscard]] static QByteArray encodeWebp( const QImage& image, int quality );
  /**
   * @brief The indexed format, when the image has at most max_colors colours.
   * @return The bytes; empty when the image has more colours (the count stops at the first one past the limit).
   */
  [[nodiscard]] static QByteArray encodeIndexed( const QImage& image, int max_colors );
  /** @brief How many colours image has, counting no further than limit + 1: a photograph is refused after a few dozen pixels. */
  [[nodiscard]] static int countColors( const QImage& image, int limit );
};

#endif // MM_SCREENSHAREIMAGECODEC_H
