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

#include "AttachmentThumbnailMaker.h"
#include "SafePictureReader.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>

namespace AttachmentThumbnailMaker
{

namespace
{

/** @brief The one way: reader's picture, scaled while decoding, encoded as the thumbnail. */
QByteArray fromReader( QImageReader& reader )
{
  // The scaled size applies to the picture as stored, before its
  // orientation: one factor on both sides keeps the proportions either way.
  reader.setAutoTransform( true );
  const QSize stored_size = reader.size();
  if( stored_size.isValid() && ( stored_size.width() > c_longestSide || stored_size.height() > c_longestSide ) )
    reader.setScaledSize( stored_size.scaled( c_longestSide, c_longestSide, Qt::KeepAspectRatio ) );

  QImage image = reader.read();
  if( image.isNull() )
    return QByteArray();
  // A format that tells no size before decoding is scaled afterwards.
  if( image.width() > c_longestSide || image.height() > c_longestSide )
    image = image.scaled( c_longestSide, c_longestSide, Qt::KeepAspectRatio, Qt::SmoothTransformation );

  // **JPEG unless the picture is transparent**: JPEG has no alpha, and a
  // logo's transparent background would turn black.
  const bool keeps_alpha = image.hasAlphaChannel();
  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  if( !image.save( &buffer, keeps_alpha ? "PNG" : "JPEG", keeps_alpha ? -1 : c_jpegQuality ) )
    return QByteArray();
  return bytes;
}

} // anonymous namespace

QByteArray fromFile( const QString& file_path )
{
  QImageReader reader( file_path );
  SafePictureReader::prepare( reader );
  return fromReader( reader );
}

QByteArray fromBytes( const QByteArray& picture_bytes )
{
  QBuffer buffer;
  buffer.setData( picture_bytes );
  buffer.open( QIODevice::ReadOnly );
  QImageReader reader( &buffer );
  SafePictureReader::prepare( reader );
  return fromReader( reader );
}

} // namespace AttachmentThumbnailMaker
