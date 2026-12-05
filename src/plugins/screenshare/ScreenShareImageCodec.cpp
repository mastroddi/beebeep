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


#include "ScreenShareImageCodec.h"
#include "BoundedInflate.h"

#include <QBuffer>
#include <QDataStream>
#include <QHash>
#include <QImageReader>
#include <QImageWriter>
#include <QIODevice>

#include <algorithm>
#include <QList>

namespace
{

/** The ARGB value of pixel x on a Format_RGB32 scan line, alpha forced opaque. */
inline quint32 pixelAt( const QImage& image, int x, int y )
{
  return reinterpret_cast<const quint32*>( image.constScanLine( y ) )[ x ] | 0xFF000000u;
}

/** The bits of JPEG, PNG and the indexed format, which every build has; WebP's bit when formats has "webp". */
quint32 codecsOf( const QList<QByteArray>& formats )
{
  quint32 codecs = screenShareCodecBit( ScreenShareCodec::Jpeg ) | screenShareCodecBit( ScreenShareCodec::Png )
                   | screenShareCodecBit( ScreenShareCodec::IndexedZlib );
  if( formats.contains( QByteArrayLiteral( "webp" ) ) )
    codecs |= screenShareCodecBit( ScreenShareCodec::Webp );
  return codecs;
}

QByteArray encodeFile( const QImage& image, const char* format, int quality, int compression )
{
  QByteArray bytes;
  QBuffer buffer( &bytes );
  buffer.open( QIODevice::WriteOnly );
  QImageWriter writer( &buffer, format );
  if( quality >= 0 )
    writer.setQuality( quality );
  if( compression >= 0 )
    writer.setCompression( compression );
  if( !writer.write( image ) )
    return QByteArray();
  return bytes;
}

QImage asRgb32( const QImage& image )
{
  return image.format() == QImage::Format_RGB32 ? image : image.convertToFormat( QImage::Format_RGB32 );
}

QImage decodeFile( const QByteArray& bytes, const char* format, const QSize& expected )
{
  QBuffer buffer;
  buffer.setData( bytes );
  buffer.open( QIODevice::ReadOnly );
  QImageReader reader( &buffer, format );
  reader.setAutoTransform( false );
  // **The header's size first**: a tile that says it is larger than its place is refused before a pixel is allocated.
  const QSize said = reader.size();
  if( said.isValid() && said != expected )
    return QImage();
  return reader.read();
}

QImage decodeIndexed( const QByteArray& bytes, const QSize& expected )
{
  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  quint16 palette_size = 0;
  stream >> palette_size;
  if( stream.status() != QDataStream::Ok || palette_size == 0 || palette_size > 256 )
    return QImage();
  QList<quint32> palette( palette_size );
  for( quint32& color : palette )
    stream >> color;
  if( stream.status() != QDataStream::Ok )
    return QImage();
  const qsizetype header = 2 + 4 * static_cast<qsizetype>( palette_size );
  const qsizetype pixels = static_cast<qsizetype>( expected.width() ) * expected.height();
  if( pixels <= 0 )
    return QImage();
  // A peer's frame: inflated up to the tile's own pixel count and not one byte past it (BoundedInflate).
  bool inflated = false;
  const QByteArray indices = BoundedInflate::inflateQCompressed( bytes.mid( header ), pixels, &inflated );
  if( !inflated || indices.size() != pixels )
    return QImage();
  QImage image( expected, QImage::Format_RGB32 );
  if( image.isNull() )
    return QImage();
  const auto* index = reinterpret_cast<const quint8*>( indices.constData() );
  for( int y = 0; y < expected.height(); ++y )
  {
    auto* line = reinterpret_cast<quint32*>( image.scanLine( y ) );
    for( int x = 0; x < expected.width(); ++x, ++index )
    {
      if( *index >= palette_size )
        return QImage();
      line[ x ] = palette.at( *index ) | 0xFF000000u;
    }
  }
  return image;
}

} // namespace

QImage ScreenShareImageCodec::decode( ScreenShareCodec codec, const QByteArray& bytes, const QSize& expected )
{
  if( bytes.isEmpty() || expected.isEmpty() )
    return QImage();
  QImage image;
  switch( codec )
  {
  case ScreenShareCodec::Jpeg:
    image = decodeFile( bytes, "jpeg", expected );
    break;
  case ScreenShareCodec::Png:
    image = decodeFile( bytes, "png", expected );
    break;
  case ScreenShareCodec::IndexedZlib:
    image = decodeIndexed( bytes, expected );
    break;
  case ScreenShareCodec::Webp:
    image = decodeFile( bytes, "webp", expected );
    break;
  case ScreenShareCodec::NumCodecs:
    return QImage();
  }
  if( image.isNull() || image.size() != expected )
    return QImage();
  return asRgb32( image );
}

quint32 ScreenShareImageCodec::decodableCodecs()
{
  static const quint32 codecs = codecsOf( QImageReader::supportedImageFormats() );
  return codecs;
}

quint32 ScreenShareImageCodec::encodableCodecs()
{
  static const quint32 codecs = codecsOf( QImageWriter::supportedImageFormats() );
  return codecs;
}

QByteArray ScreenShareImageCodec::encodeJpeg( const QImage& image, int quality )
{
  return encodeFile( asRgb32( image ), "jpeg", std::clamp( quality, 10, 100 ), -1 );
}

QByteArray ScreenShareImageCodec::encodePng( const QImage& image )
{
  return encodeFile( asRgb32( image ), "png", -1, 1 );
}

QByteArray ScreenShareImageCodec::encodeWebp( const QImage& image, int quality )
{
  if( ( encodableCodecs() & screenShareCodecBit( ScreenShareCodec::Webp ) ) == 0 )
    return QByteArray();
  return encodeFile( asRgb32( image ), "webp", std::clamp( quality, 10, c_webpLossless ), -1 );
}

int ScreenShareImageCodec::countColors( const QImage& image, int limit )
{
  const QImage rgb = asRgb32( image );
  QHash<quint32, int> seen;
  seen.reserve( std::min( limit + 1, 257 ) );
  for( int y = 0; y < rgb.height(); ++y )
  {
    for( int x = 0; x < rgb.width(); ++x )
    {
      seen.insert( pixelAt( rgb, x, y ), 0 );
      if( seen.size() > limit )
        return static_cast<int>( seen.size() );
    }
  }
  return static_cast<int>( seen.size() );
}

QByteArray ScreenShareImageCodec::encodeIndexed( const QImage& image, int max_colors )
{
  const int limit = std::clamp( max_colors, 1, 256 );
  const QImage rgb = asRgb32( image );
  if( rgb.isNull() )
    return QByteArray();
  QHash<quint32, quint8> palette_index;
  QList<quint32> palette;
  QByteArray indices( static_cast<qsizetype>( rgb.width() ) * rgb.height(), Qt::Uninitialized );
  auto* index = reinterpret_cast<quint8*>( indices.data() );
  for( int y = 0; y < rgb.height(); ++y )
  {
    for( int x = 0; x < rgb.width(); ++x, ++index )
    {
      const quint32 color = pixelAt( rgb, x, y );
      auto found = palette_index.constFind( color );
      if( found == palette_index.constEnd() )
      {
        if( palette.size() >= limit )
          return QByteArray(); // one colour too many: not this codec
        found = palette_index.insert( color, static_cast<quint8>( palette.size() ) );
        palette.append( color );
      }
      *index = found.value();
    }
  }
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream << static_cast<quint16>( palette.size() );
  for( const quint32 color : std::as_const( palette ) )
    stream << color;
  const QByteArray packed = qCompress( indices, c_indexedCompressionLevel );
  stream.writeRawData( packed.constData(), static_cast<int>( packed.size() ) );
  return bytes;
}
