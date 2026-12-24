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

#include "MiniAppIcon.h"

#include <QPainter>
#include <QPainterPath>

namespace MiniAppIcon
{

QImage rendered( const QImage& image, int size )
{
  if( image.isNull() || size < 1 )
    return QImage();
  QImage out( size, size, QImage::Format_ARGB32_Premultiplied );
  out.fill( Qt::transparent );
  QPainter painter( &out );
  painter.setRenderHint( QPainter::Antialiasing );
  painter.setRenderHint( QPainter::SmoothPixmapTransform );
  QPainterPath shape;
  const qreal radius = size * c_cornerShare;
  shape.addRoundedRect( QRectF( 0, 0, size, size ), radius, radius );
  painter.setClipPath( shape );
  // Averaged first where it gets smaller: the painter alone skips pixels past half the size, and a row's icon loses its lines.
  const bool smaller = image.width() > size && image.height() > size;
  painter.drawImage( QRectF( 0, 0, size, size ), smaller ? image.scaled( size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ) : image );
  painter.end();
  return out;
}

QImage fromPng( const QByteArray& png, int size )
{
  QImage image;
  if( !image.loadFromData( png, "PNG" ) || image.width() != c_side || image.height() != c_side )
    return QImage();
  return rendered( image, size );
}

} // namespace MiniAppIcon
