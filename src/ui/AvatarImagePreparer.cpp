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

#include "AvatarImagePreparer.h"
#include "PngImage.h"
#include "SafePictureReader.h"

#include <QBuffer>
#include <QImageReader>

namespace AvatarImagePreparer
{

QByteArray pngFromFile( const QString& file_path )
{
  QImageReader reader( file_path );
  SafePictureReader::prepare( reader );
  reader.setAutoTransform( true );
  return pngFromImage( reader.read() );
}

QByteArray pngFromImage( const QImage& image )
{
  if( image.isNull() )
    return QByteArray();

  const QImage scaled = ( image.width() > PngImage::c_maxAvatarDimension || image.height() > PngImage::c_maxAvatarDimension )
    ? image.scaled( PngImage::c_maxAvatarDimension, PngImage::c_maxAvatarDimension, Qt::KeepAspectRatio, Qt::SmoothTransformation )
    : image;

  QByteArray png_bytes;
  QBuffer buffer( &png_bytes );
  buffer.open( QIODevice::WriteOnly );
  if( !scaled.save( &buffer, "PNG" ) )
    return QByteArray();
  return png_bytes;
}

} // namespace AvatarImagePreparer
