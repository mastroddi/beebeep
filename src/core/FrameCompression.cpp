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

#include "FrameCompression.h"
#include "BoundedInflate.h"
#include "FrameLimits.h"

#include <zlib.h>

#include <limits>

namespace
{
/** zlib's windowBits for a raw deflate stream: the 32 KiB window, no header, no checksum. */
constexpr int c_rawWindowBits = -15;
/** zlib's default memory level. */
constexpr int c_memLevel = 8;

/** bytes as one raw deflate stream at zlib's default level; empty when zlib refuses. */
QByteArray deflateRaw( const QByteArray& bytes )
{
  z_stream stream{};
  if( deflateInit2( &stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, c_rawWindowBits, c_memLevel, Z_DEFAULT_STRATEGY ) != Z_OK )
    return QByteArray();
  QByteArray output( static_cast<qsizetype>( deflateBound( &stream, static_cast<uLong>( bytes.size() ) ) ), Qt::Uninitialized );
  stream.next_in = reinterpret_cast<Bytef*>( const_cast<char*>( bytes.constData() ) );
  stream.avail_in = static_cast<uInt>( bytes.size() );
  stream.next_out = reinterpret_cast<Bytef*>( output.data() );
  stream.avail_out = static_cast<uInt>( output.size() );
  const int status = deflate( &stream, Z_FINISH );
  const qsizetype written = output.size() - static_cast<qsizetype>( stream.avail_out );
  deflateEnd( &stream );
  if( status != Z_STREAM_END )
    return QByteArray();
  output.resize( written );
  return output;
}

} // anonymous namespace

namespace FrameCompression
{

QByteArray pack( const QByteArray& bytes, bool try_deflate, bool* deflated )
{
  if( deflated != nullptr )
    *deflated = false;
  // A frame is at most FrameLimits::c_maxFrameBytes: never past what one deflate call takes.
  if( try_deflate && bytes.size() >= c_minCompressedBytes && bytes.size() <= std::numeric_limits<uInt>::max() / 2 )
  {
    const QByteArray stream = deflateRaw( bytes );
    if( !stream.isEmpty() && stream.size() < bytes.size() && bytes.size() <= maxInflatedBytes( stream.size() ) )
    {
      if( deflated != nullptr )
        *deflated = true;
      return char( FrameEncoding::Deflate ) + stream;
    }
  }
  return char( FrameEncoding::Raw ) + bytes;
}

QByteArray unpack( const QByteArray& packed, bool* ok )
{
  Q_ASSERT( ok != nullptr );
  *ok = false;
  if( packed.isEmpty() )
    return QByteArray();

  const quint8 encoding = static_cast<quint8>( packed.at( 0 ) );
  switch( encoding )
  {
  case static_cast<quint8>( FrameEncoding::Raw ):
    *ok = true;
    return packed.mid( 1 );

  case static_cast<quint8>( FrameEncoding::Deflate ):
    return BoundedInflate::inflateRaw( packed.mid( 1 ), maxInflatedBytes( packed.size() - 1 ), ok );

  default:
    return QByteArray();
  }
}

} // namespace FrameCompression
