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

#include "SafePictureReader.h"
#include "Log.h"

#include <QBuffer>
#include <QImageReader>

namespace
{

// The raster formats Qt's own readers and the deployed image plugins name.
constexpr const char* c_allowedFormats[] = { "avif", "bmp", "gif", "heic", "heif", "ico", "jpeg", "jpg", "png", "tif", "tiff", "webp" };

// The same formats by MIME type, whether or not this computer has their reader: a received HEIC is a
// picture on a computer that cannot draw it too.
constexpr const char* c_allowedMimeTypes[] = { "image/avif", "image/bmp", "image/gif", "image/heic", "image/heif", "image/jpeg",
                                               "image/png", "image/tiff", "image/webp", "image/x-icon", "image/vnd.microsoft.icon" };

// A name no reader has: a reader given it and no autodetection reads nothing.
constexpr const char* c_refusedFormat = "refused";

} // namespace

namespace SafePictureReader
{

bool isAllowedFormat( const QByteArray& format )
{
  const QByteArray lower = format.toLower();
  for( const char* allowed : c_allowedFormats )
  {
    if( lower == allowed )
      return true;
  }
  return false;
}

bool isAllowedMimeType( const QByteArray& mime_type )
{
  const QByteArray lower = mime_type.toLower();
  for( const char* allowed : c_allowedMimeTypes )
  {
    if( lower == allowed )
      return true;
  }
  return false;
}

bool prepare( QImageReader& reader )
{
  // **Deliberately the static sniff on the device, never reader.format()**:
  // format() makes the reader's own handler for what it finds, and a
  // format set afterwards does not replace it -- a refused SVG would still
  // be read through the SVG handler.
  QIODevice* device = reader.device();
  QByteArray format;
  if( device && ( device->isOpen() || device->open( QIODevice::ReadOnly ) ) )
    format = QImageReader::imageFormat( device ); // reads the first bytes and puts the device back
  reader.setAutoDetectImageFormat( false );
  if( isAllowedFormat( format ) )
  {
    reader.setFormat( format );
    return true;
  }
  if( !format.isEmpty() )
    qCWarning( lcUi ) << "SafePictureReader refuses to decode a picture of format" << format.left( 16 ).constData();
  // No device: whatever is asked of the reader now, it reads nothing.
  reader.setFormat( c_refusedFormat );
  reader.setDevice( nullptr );
  return false;
}

QImage fromData( const QByteArray& bytes )
{
  QBuffer buffer;
  buffer.setData( bytes );
  if( !buffer.open( QIODevice::ReadOnly ) )
    return QImage();
  QImageReader reader( &buffer );
  if( !prepare( reader ) )
    return QImage();
  return reader.read();
}

} // namespace SafePictureReader
