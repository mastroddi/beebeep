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

#include "PngImage.h"

#include <QtEndian>

namespace
{

constexpr qsizetype c_chunkLengthBytes = 4;
constexpr qsizetype c_chunkTypeBytes = 4;
constexpr qsizetype c_chunkCrcBytes = 4;
constexpr quint32 c_ihdrDataBytes = 13;
/** @brief PNG itself caps each dimension at 2^31 - 1. */
constexpr quint32 c_maxPngDimension = 0x7FFFFFFF;

/** @brief The eight bytes every PNG starts with. */
QByteArray pngSignature()
{
  return QByteArrayLiteral( "\x89PNG\r\n\x1a\n" );
}

quint32 readBigEndian32( const QByteArray& bytes, qsizetype offset )
{
  return qFromBigEndian<quint32>( reinterpret_cast<const uchar*>( bytes.constData() + offset ) );
}

} // anonymous namespace

namespace PngImage
{

QSize dimensions( const QByteArray& bytes )
{
  const qsizetype ihdr_offset = pngSignature().size();
  const qsizetype ihdr_data_offset = ihdr_offset + c_chunkLengthBytes + c_chunkTypeBytes;
  if( bytes.size() < ihdr_data_offset + static_cast<qsizetype>( c_ihdrDataBytes ) || !bytes.startsWith( pngSignature() ) )
    return QSize();

  if( readBigEndian32( bytes, ihdr_offset ) != c_ihdrDataBytes
      || bytes.mid( ihdr_offset + c_chunkLengthBytes, c_chunkTypeBytes ) != QByteArrayLiteral( "IHDR" ) )
    return QSize();

  const quint32 width = readBigEndian32( bytes, ihdr_data_offset );
  const quint32 height = readBigEndian32( bytes, ihdr_data_offset + 4 );
  if( width == 0 || height == 0 || width > c_maxPngDimension || height > c_maxPngDimension )
    return QSize();

  return QSize( static_cast<int>( width ), static_cast<int>( height ) );
}

bool isAcceptableAvatar( const QByteArray& bytes )
{
  if( bytes.size() > c_maxAvatarBytes )
    return false;

  const QSize size = dimensions( bytes );
  return size.isValid() && size.width() <= c_maxAvatarDimension && size.height() <= c_maxAvatarDimension;
}

QByteArray untilEnd( const QByteArray& bytes )
{
  // Walks the chunk list rather than searching for the text "IEND", which
  // could just as well occur inside compressed image data.
  if( !bytes.startsWith( pngSignature() ) )
    return QByteArray();

  qsizetype offset = pngSignature().size();
  while( offset + c_chunkLengthBytes + c_chunkTypeBytes <= bytes.size() )
  {
    const quint32 data_length = readBigEndian32( bytes, offset );
    const qint64 chunk_end = static_cast<qint64>( offset ) + c_chunkLengthBytes + c_chunkTypeBytes + data_length + c_chunkCrcBytes;
    if( chunk_end > bytes.size() )
      return QByteArray();

    if( bytes.mid( offset + c_chunkLengthBytes, c_chunkTypeBytes ) == QByteArrayLiteral( "IEND" ) )
      return bytes.left( static_cast<qsizetype>( chunk_end ) );

    offset = static_cast<qsizetype>( chunk_end );
  }

  return QByteArray();
}

} // namespace PngImage
