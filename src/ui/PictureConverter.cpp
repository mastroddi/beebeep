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

#include "PictureConverter.h"
#include "Log.h"
#include "LogText.h"
#include "SafePictureReader.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>

namespace PictureConverter
{

QByteArray toWebp( const QString& file_path )
{
  QImageReader reader( file_path );
  SafePictureReader::prepare( reader );
  reader.setAutoTransform( true );
  const QImage image = reader.read();
  if( image.isNull() )
  {
    qCDebug( lcUi ) << "PictureConverter: cannot read" << qPrintable( LogText::path( file_path ) ) << "as a picture:" << qPrintable( reader.errorString() );
    return QByteArray();
  }

  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  QImageWriter writer( &buffer, "webp" );
  writer.setQuality( c_quality );
  if( !writer.write( image ) )
  {
    qCWarning( lcUi ) << "PictureConverter: cannot convert" << qPrintable( LogText::path( file_path ) ) << ":" << qPrintable( writer.errorString() );
    return QByteArray();
  }

  qCDebug( lcUi ) << "PictureConverter:" << qPrintable( LogText::path( file_path ) ) << "converted to" << bytes.size() << "bytes of WebP";
  return bytes;
}

} // namespace PictureConverter
