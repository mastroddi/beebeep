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


#ifndef MM_SCREENSHAREOPERATION_H
#define MM_SCREENSHAREOPERATION_H

#include "ScreenShareCodec.h"
#include "ScreenShareQuality.h"

#include <QByteArray>
#include <QPoint>
#include <QRect>

/**
 * @struct ScreenShareOperation
 * @brief One drawing step of a frame: what the viewer does to its picture of the shared screen.
 *
 * Kinds are explicit and append-only, and on the wire each one carries its
 * length (ScreenShareFramePayload), so a viewer skips a kind it does not
 * know -- though the sharer sends one only to a viewer whose plugin
 * version has it. Every kind of v1 is decoded by every viewer from the
 * first version, so a sharer could start emitting one later (Copy, the
 * cache) without a version check: the viewer is static inside the phone
 * apps, the sharer grows.
 * A plain data holder: bare fields, built by the factories below.
 */
struct ScreenShareOperation
{
  /** @brief What the step does. Explicit values: on the wire. */
  enum class Kind : quint8
  {
    Fill = 0,        /**< rect painted with color: a solid area, adjacent solid tiles of one colour merged. */
    Image = 1,       /**< bytes decoded by codec and drawn at rect; kept in slot when slot >= 0. */
    CacheRef = 2,    /**< The decoded tile of slot drawn at rect: a tile the viewer already holds. */
    Copy = 3,        /**< The pixels of rect moved to destination (a scroll, a window moved); overlapping copies honour row order. */
    CursorShape = 4, /**< The pointer's new shape: rect's size, hotSpot, bytes the pixels as big-endian quint32 0xAARRGGBB, row by row. Sent only when it changes. */
    NumKinds         /**< Sentinel one past the last real kind -- range check only, never sent. */
  };

  Kind kind{ Kind::Fill };
  QRect rect;                                              /**< Fill, Image, CacheRef: where; Copy: the source; CursorShape: the size (its top-left unused). */
  quint32 color{ 0 };                                      /**< Fill: 0xAARRGGBB. */
  ScreenShareCodec codec{ ScreenShareCodec::Png };         /**< Image. */
  ScreenShareQuality quality{ ScreenShareQuality::Lossless }; /**< Image: the classifier's choice, on the sharer only: never sent. */
  qint32 slot{ -1 };                                       /**< Image: the cache slot the sharer chose for the decoded tile, -1 for none; CacheRef: the slot drawn. */
  QByteArray bytes;                                        /**< Image: the encoded tile; CursorShape: the pointer's pixels. */
  QPoint destination;                                      /**< Copy: where rect's top-left goes. */
  QPoint hotSpot;                                          /**< CursorShape: the pointer's active point inside its image. */

  [[nodiscard]] static ScreenShareOperation fill( const QRect& rect, quint32 color );
  [[nodiscard]] static ScreenShareOperation image( const QRect& rect, ScreenShareCodec codec, ScreenShareQuality quality, const QByteArray& bytes, qint32 slot = -1 );
  [[nodiscard]] static ScreenShareOperation cacheRef( const QRect& rect, qint32 slot );
  [[nodiscard]] static ScreenShareOperation copy( const QRect& source, const QPoint& destination );
  [[nodiscard]] static ScreenShareOperation cursorShape( int width, int height, const QPoint& hot_spot, const QByteArray& pixels );

  [[nodiscard]] bool operator==( const ScreenShareOperation& other ) const = default;
};

#endif // MM_SCREENSHAREOPERATION_H
