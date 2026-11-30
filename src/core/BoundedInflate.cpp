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

#include "BoundedInflate.h"

#include <QtEndian>

#include <zlib.h>

#include <algorithm>
#include <limits>

namespace
{
/** qCompress()'s own header: the size it claims, big-endian. */
constexpr qsizetype c_sizeHeaderBytes = 4;
/** How much the output grows at a time when the first allocation is not enough. */
constexpr qint64 c_growthBytes = 64 * 1024;
/** zlib's windowBits for a zlib stream (header and checksum) and for a raw deflate one. */
constexpr int c_zlibWindowBits = 15;
constexpr int c_rawWindowBits = -15;

/**
 * input inflated as window_bits says, into a buffer that never grows past
 * max_bytes + 1: one byte over the bound ends it, and a stream of exactly
 * the bound always has the room to read through to its end (zlib may fill
 * the output before it has read the last block's end marker).
 */
QByteArray inflateStream( const char* input, qsizetype input_size, qint64 first_allocation, int window_bits, qint64 max_bytes, bool* ok )
{
  *ok = false;
  if( input_size <= 0 || max_bytes < 0 )
    return QByteArray();

  const qint64 ceiling = max_bytes + 1;
  QByteArray output;
  output.resize( static_cast<qsizetype>( std::clamp<qint64>( first_allocation, 1, ceiling ) ) );

  z_stream stream{};
  if( inflateInit2( &stream, window_bits ) != Z_OK )
    return QByteArray();

  stream.next_in = reinterpret_cast<Bytef*>( const_cast<char*>( input ) );
  stream.avail_in = static_cast<uInt>( std::min<qsizetype>( input_size, std::numeric_limits<uInt>::max() ) );
  qsizetype input_left = input_size - static_cast<qsizetype>( stream.avail_in );
  qint64 produced = 0;
  int status = Z_OK;

  while( status == Z_OK && produced <= max_bytes )
  {
    if( produced == output.size() )
      output.resize( static_cast<qsizetype>( std::min<qint64>( produced + c_growthBytes, ceiling ) ) );
    if( stream.avail_in == 0 && input_left > 0 )
    {
      stream.avail_in = static_cast<uInt>( std::min<qsizetype>( input_left, std::numeric_limits<uInt>::max() ) );
      input_left -= static_cast<qsizetype>( stream.avail_in );
    }
    stream.next_out = reinterpret_cast<Bytef*>( output.data() ) + produced;
    stream.avail_out = static_cast<uInt>( std::min<qint64>( output.size() - produced, std::numeric_limits<uInt>::max() ) );
    const uInt room = stream.avail_out;
    status = ::inflate( &stream, Z_NO_FLUSH );
    produced += room - stream.avail_out;
    if( status == Z_BUF_ERROR && stream.avail_out > 0 )
      break; // no progress with room left: the input ended before the stream did
    if( status == Z_BUF_ERROR )
      status = Z_OK; // only out of room: grow and go on
  }
  inflateEnd( &stream );

  if( status != Z_STREAM_END || produced > max_bytes )
    return QByteArray();
  output.resize( static_cast<qsizetype>( produced ) );
  *ok = true;
  return output;
}

} // anonymous namespace

namespace BoundedInflate
{

QByteArray inflateQCompressed( const QByteArray& compressed, qint64 max_bytes, bool* ok )
{
  Q_ASSERT( ok != nullptr );
  *ok = false;
  if( compressed.size() < c_sizeHeaderBytes || max_bytes < 0 )
    return QByteArray();

  // The stated size sizes the first allocation only, never more than the bound.
  const qint64 stated = qFromBigEndian<quint32>( compressed.constData() );
  if( compressed.size() == c_sizeHeaderBytes )
  {
    // qCompress() of nothing: its header alone, saying zero.
    *ok = stated == 0;
    return QByteArray();
  }
  return inflateStream( compressed.constData() + c_sizeHeaderBytes, compressed.size() - c_sizeHeaderBytes, stated, c_zlibWindowBits, max_bytes, ok );
}

QByteArray inflateRaw( const QByteArray& deflated, qint64 max_bytes, bool* ok )
{
  Q_ASSERT( ok != nullptr );
  // No stated size here: the first allocation is a guess, grown as the stream needs.
  return inflateStream( deflated.constData(), deflated.size(), std::min<qint64>( deflated.size() * 4, c_growthBytes ), c_rawWindowBits, max_bytes, ok );
}

QString zlibRuntimeVersion()
{
  return QString::fromLatin1( ::zlibVersion() );
}

} // namespace BoundedInflate
