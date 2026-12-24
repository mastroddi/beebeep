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

#include "SharedImage.h"

#include <QBuffer>
#include <QColorSpace>
#include <QImageReader>
#include <QPainter>

SharedImage SharedImage::fromBytes( const QByteArray& bytes )
{
  SharedImage shared;
  QBuffer buffer;
  buffer.setData( bytes );
  if( !buffer.open( QIODevice::ReadOnly ) )
    return shared;
  const QByteArray format = QImageReader::imageFormat( &buffer );
  if( format != "png" && format != "jpeg" )
    return shared;

  QImageReader reader( &buffer, format );
  reader.setAutoDetectImageFormat( false );
  reader.setAutoTransform( true );
  const QSize size = reader.size();
  if( size.isEmpty() )
    return shared;
  if( qint64( size.width() ) * size.height() > c_maxPixels )
  {
    shared.m_refusal = SharedImageRefusal::TooLarge;
    return shared;
  }
  QImage decoded = reader.read();
  if( decoded.isNull() )
    return shared;
  if( decoded.colorSpace().isValid() && decoded.colorSpace() != QColorSpace( QColorSpace::SRgb ) )
    decoded.convertToColorSpace( QColorSpace::SRgb );
  decoded.setDevicePixelRatio( 1.0 );

  QImage clean( decoded.size(), decoded.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32 );
  if( clean.isNull() )
    return shared;
  {
    QPainter painter( &clean );
    painter.setCompositionMode( QPainter::CompositionMode_Source );
    painter.drawImage( 0, 0, decoded );
  }
  shared.m_picture = clean;
  shared.m_refusal = SharedImageRefusal::None;
  return shared;
}
