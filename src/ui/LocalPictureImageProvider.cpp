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
#include "LocalPictureImageProvider.h"
#include "Log.h"
#include "SafePictureReader.h"

#include <QDir>
#include <QImageReader>
#include <QUrl>

#include <algorithm>

namespace
{

const QString c_contentScheme = QStringLiteral( "content://" );

/** @return The path an id names, or empty when it names none: the hex of its percent-encoding, decoded once; absolute or an Android content URI. */
QString pathOf( const QString& id )
{
  if( id.isEmpty() || id.size() % 2 != 0 )
    return QString();
  const bool hex_only = std::all_of( id.cbegin(), id.cend(), []( QChar c ) { return c.isDigit() || ( c.toLower() >= QLatin1Char( 'a' ) && c.toLower() <= QLatin1Char( 'f' ) ); } );
  if( !hex_only )
    return QString();
  const QString path = QUrl::fromPercentEncoding( QByteArray::fromHex( id.toLatin1() ) );
  if( path.startsWith( c_contentScheme ) )
    return path;
  if( path.isEmpty() || !QDir::isAbsolutePath( path ) )
    return QString();
  return path;
}

/** @return size fitted inside requested_size, keeping its shape and never enlarged; a zero side of requested_size is free. */
QSize fitted( const QSize& size, const QSize& requested_size )
{
  if( size.isEmpty() || ( requested_size.width() <= 0 && requested_size.height() <= 0 ) )
    return size;
  const int bound_width = requested_size.width() > 0 ? requested_size.width() : size.width();
  const int bound_height = requested_size.height() > 0 ? requested_size.height() : size.height();
  if( size.width() <= bound_width && size.height() <= bound_height )
    return size;
  return size.scaled( bound_width, bound_height, Qt::KeepAspectRatio ).expandedTo( QSize( 1, 1 ) );
}

} // namespace

LocalPictureImageProvider::LocalPictureImageProvider()
  : QQuickImageProvider( QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading )
{
}

QImage LocalPictureImageProvider::requestImage( const QString& id, QSize* size, const QSize& requested_size )
{
  const QString path = pathOf( id );
  QImage image;
  if( path.isEmpty() )
  {
    qCWarning( lcUi ) << "LocalPictureImageProvider refused an id that names no absolute path";
  }
  else
  {
    QImageReader reader( path );
    if( SafePictureReader::prepare( reader ) )
    {
      reader.setAutoTransform( true );
      // The size asked is upright; the reader scales the picture as stored, before turning it.
      const bool turned = reader.transformation() & QImageIOHandler::TransformationRotate90;
      const QSize stored = reader.size();
      if( stored.isValid() )
      {
        const QSize asked = turned ? requested_size.transposed() : requested_size;
        const QSize target = fitted( stored, asked );
        if( target != stored )
          reader.setScaledSize( target );
      }
      image = reader.read();
    }
  }
  if( size )
    *size = image.size();
  return image;
}

QUrl LocalPictureImageProvider::url( const QString& path )
{
  return QUrl( QStringLiteral( "image://localpicture/" ) + QString::fromLatin1( QUrl::toPercentEncoding( path ).toHex() ) );
}
