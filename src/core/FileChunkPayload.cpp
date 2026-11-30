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

#include "FileChunkPayload.h"
#include "WireFlags.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** version(1) + messageId(16) + byteOffset(8) + isLast(1) + data length prefix(4) -- see toByteArray()'s own reserve() call. */
constexpr qint64 c_headerSizeEstimate = 30;
}

FileChunkPayload::FileChunkPayload( const QUuid& message_id, FileSizeType byte_offset, QByteArray data, bool is_last )
  : m_messageId( message_id )
  , m_byteOffset( byte_offset )
  , m_data( std::move( data ) )
  , m_isLast( is_last )
{
}

QByteArray FileChunkPayload::toByteArray() const
{
  QByteArray bytes;
  bytes.reserve( c_headerSizeEstimate + m_data.size() );

  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << m_messageId
         << static_cast<qint64>( m_byteOffset )
         << m_isLast
         << m_data;

  return bytes;
}

FileChunkPayload FileChunkPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return FileChunkPayload();

  FileChunkPayload data;
  qint64 byte_offset = 0;

  stream >> data.m_messageId
         >> byte_offset;
  data.m_isLast = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's
  stream >> data.m_data;

  if( stream.status() != QDataStream::Ok || byte_offset < 0 )
    return FileChunkPayload();

  data.m_byteOffset = static_cast<FileSizeType>( byte_offset );

  if( ok != nullptr )
    *ok = true;

  return data;
}
