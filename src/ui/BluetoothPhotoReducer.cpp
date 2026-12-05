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

#include "BluetoothPhotoReducer.h"
#include "Log.h"
#include "LogText.h"
#include "SafePictureReader.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>

#include <algorithm>

namespace
{

/** @brief image as WebP at quality; empty when this device has no WebP writer. */
QByteArray webpOf( const QImage& image, int quality )
{
  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  QImageWriter writer( &buffer, "webp" );
  writer.setQuality( quality );
  if( !writer.write( image ) )
    return QByteArray();
  return bytes;
}

/**
 * @brief The bytes of the highest quality that fits target_bytes, empty when none does.
 * @param smallest Kept as the smallest encoding made so far, across calls.
 */
QByteArray fittingWebpOf( const QImage& image, qint64 target_bytes, QByteArray* smallest )
{
  for( int quality = BluetoothPhotoReducer::c_firstQuality; quality >= BluetoothPhotoReducer::c_lowestQuality; quality -= BluetoothPhotoReducer::c_qualityStep )
  {
    const QByteArray bytes = webpOf( image, quality );
    if( bytes.isEmpty() )
      return QByteArray();
    if( smallest->isEmpty() || bytes.size() < smallest->size() )
      *smallest = bytes;
    if( bytes.size() <= target_bytes )
      return bytes;
  }
  return QByteArray();
}

/** @brief image scaled down to longest_side, never up. */
QImage scaledWithin( const QImage& image, int longest_side )
{
  if( image.width() <= longest_side && image.height() <= longest_side )
    return image;
  return image.scaled( longest_side, longest_side, Qt::KeepAspectRatio, Qt::SmoothTransformation );
}

/** @brief image on white: a transparent background would otherwise come out as whatever the receiver draws behind it. */
QImage opaqueOnWhite( const QImage& image )
{
  if( !image.hasAlphaChannel() )
    return image;
  QImage opaque( image.size(), QImage::Format_RGB32 );
  opaque.fill( Qt::white );
  QPainter painter( &opaque );
  painter.drawImage( 0, 0, image );
  painter.end();
  return opaque;
}

} // anonymous namespace

namespace BluetoothPhotoReducer
{

QByteArray reduce( const QString& file_path, int longest_side, int smallest_side, qint64 target_bytes )
{
  QImageReader reader( file_path );
  SafePictureReader::prepare( reader );
  // The scaled size applies to the picture as stored, before its
  // orientation: one factor on both sides keeps the proportions either way.
  reader.setAutoTransform( true );
  const QSize stored_size = reader.size();
  if( stored_size.isValid() && ( stored_size.width() > longest_side || stored_size.height() > longest_side ) )
    reader.setScaledSize( stored_size.scaled( longest_side, longest_side, Qt::KeepAspectRatio ) );

  QImage image = reader.read();
  if( image.isNull() )
  {
    qCDebug( lcUi ) << "BluetoothPhotoReducer: cannot read" << qPrintable( LogText::path( file_path ) ) << "as a picture:" << qPrintable( reader.errorString() );
    return QByteArray();
  }
  // A format that tells no size before decoding is scaled afterwards.
  image = opaqueOnWhite( scaledWithin( image, longest_side ) );

  QByteArray smallest;
  QByteArray bytes = fittingWebpOf( image, target_bytes, &smallest );
  if( bytes.isEmpty() && !smallest.isEmpty() && smallest_side < std::max( image.width(), image.height() ) )
    bytes = fittingWebpOf( scaledWithin( image, smallest_side ), target_bytes, &smallest );
  if( bytes.isEmpty() )
    bytes = smallest; // nothing fits: the smallest made, still far below the original
  if( bytes.isEmpty() )
  {
    qCWarning( lcUi ) << "BluetoothPhotoReducer: no WebP writer on this device -- the picture goes as it is";
    return QByteArray();
  }

  qCDebug( lcUi ) << "BluetoothPhotoReducer:" << qPrintable( LogText::path( file_path ) ) << "reduced to" << bytes.size() << "bytes -- the budget" << target_bytes;
  return bytes;
}

} // namespace BluetoothPhotoReducer
