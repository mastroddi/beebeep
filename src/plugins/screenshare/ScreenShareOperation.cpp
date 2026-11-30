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


#include "ScreenShareOperation.h"

ScreenShareOperation ScreenShareOperation::fill( const QRect& rect, quint32 color )
{
  ScreenShareOperation operation;
  operation.kind = Kind::Fill;
  operation.rect = rect;
  operation.color = color;
  return operation;
}

ScreenShareOperation ScreenShareOperation::image( const QRect& rect, ScreenShareCodec codec, ScreenShareQuality quality, const QByteArray& bytes, qint32 slot )
{
  ScreenShareOperation operation;
  operation.kind = Kind::Image;
  operation.rect = rect;
  operation.codec = codec;
  operation.quality = quality;
  operation.bytes = bytes;
  operation.slot = slot;
  return operation;
}

ScreenShareOperation ScreenShareOperation::cacheRef( const QRect& rect, qint32 slot )
{
  ScreenShareOperation operation;
  operation.kind = Kind::CacheRef;
  operation.rect = rect;
  operation.slot = slot;
  return operation;
}

ScreenShareOperation ScreenShareOperation::copy( const QRect& source, const QPoint& destination )
{
  ScreenShareOperation operation;
  operation.kind = Kind::Copy;
  operation.rect = source;
  operation.destination = destination;
  return operation;
}

ScreenShareOperation ScreenShareOperation::cursorShape( int width, int height, const QPoint& hot_spot, const QByteArray& pixels )
{
  ScreenShareOperation operation;
  operation.kind = Kind::CursorShape;
  operation.rect = QRect( 0, 0, width, height );
  operation.hotSpot = hot_spot;
  operation.bytes = pixels;
  return operation;
}
