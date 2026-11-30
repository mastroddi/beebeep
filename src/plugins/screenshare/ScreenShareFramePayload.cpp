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


#include "ScreenShareFramePayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** @brief The header's bytes before the operations: version, sequence, flags, part, size, pointer, count. */
constexpr int c_headerBytes = 1 + 4 + 1 + 2 + 2 + 2 + 2 + 2 + 2;

void prepare( QDataStream& stream )
{
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
}

quint16 toWire( int value )
{
  return static_cast<quint16>( std::clamp( value, 0, 0xFFFF ) );
}

qint16 toWireSigned( int value )
{
  return static_cast<qint16>( std::clamp( value, -0x8000, 0x7FFF ) );
}

void writeRect( QDataStream& stream, const QRect& rect )
{
  stream << toWire( rect.x() ) << toWire( rect.y() ) << toWire( rect.width() ) << toWire( rect.height() );
}

QRect readRect( QDataStream& stream )
{
  quint16 x = 0;
  quint16 y = 0;
  quint16 width = 0;
  quint16 height = 0;
  stream >> x >> y >> width >> height;
  return QRect( x, y, width, height );
}

/** @brief One operation's own fields, without its kind and length. */
QByteArray bodyOf( const ScreenShareOperation& operation )
{
  QByteArray body;
  QDataStream stream( &body, QIODevice::WriteOnly );
  prepare( stream );
  switch( operation.kind )
  {
  case ScreenShareOperation::Kind::Fill:
    writeRect( stream, operation.rect );
    stream << operation.color;
    break;
  case ScreenShareOperation::Kind::Image:
    writeRect( stream, operation.rect );
    stream << static_cast<quint8>( operation.codec ) << operation.slot << operation.bytes;
    break;
  case ScreenShareOperation::Kind::CacheRef:
    writeRect( stream, operation.rect );
    stream << operation.slot;
    break;
  case ScreenShareOperation::Kind::Copy:
    writeRect( stream, operation.rect );
    stream << toWire( operation.destination.x() ) << toWire( operation.destination.y() );
    break;
  case ScreenShareOperation::Kind::CursorShape:
    stream << toWire( operation.rect.width() ) << toWire( operation.rect.height() )
           << toWireSigned( operation.hotSpot.x() ) << toWireSigned( operation.hotSpot.y() ) << operation.bytes;
    break;
  case ScreenShareOperation::Kind::NumKinds:
    break;
  }
  return body;
}

enum class BodyRead
{
  Read,    // the operation is whole
  Skipped, // well formed, but a value this build does not know (a newer codec): left out, counted
  Broken   // its known fields run past its length: the whole part is refused
};

BodyRead readBody( ScreenShareOperation::Kind kind, const QByteArray& body, ScreenShareOperation* operation )
{
  QDataStream stream( body );
  prepare( stream );
  operation->kind = kind;
  bool known_values = true;
  switch( kind )
  {
  case ScreenShareOperation::Kind::Fill:
    operation->rect = readRect( stream );
    stream >> operation->color;
    break;
  case ScreenShareOperation::Kind::Image:
  {
    operation->rect = readRect( stream );
    quint8 codec = 0;
    stream >> codec >> operation->slot >> operation->bytes;
    known_values = codec < static_cast<quint8>( ScreenShareCodec::NumCodecs );
    if( known_values )
      operation->codec = static_cast<ScreenShareCodec>( codec );
    break;
  }
  case ScreenShareOperation::Kind::CacheRef:
    operation->rect = readRect( stream );
    stream >> operation->slot;
    break;
  case ScreenShareOperation::Kind::Copy:
  {
    operation->rect = readRect( stream );
    quint16 x = 0;
    quint16 y = 0;
    stream >> x >> y;
    operation->destination = QPoint( x, y );
    break;
  }
  case ScreenShareOperation::Kind::CursorShape:
  {
    quint16 width = 0;
    quint16 height = 0;
    qint16 hot_x = 0;
    qint16 hot_y = 0;
    stream >> width >> height >> hot_x >> hot_y >> operation->bytes;
    operation->rect = QRect( 0, 0, width, height );
    operation->hotSpot = QPoint( hot_x, hot_y );
    break;
  }
  case ScreenShareOperation::Kind::NumKinds:
    return BodyRead::Skipped;
  }
  if( stream.status() != QDataStream::Ok )
    return BodyRead::Broken;
  return known_values ? BodyRead::Read : BodyRead::Skipped;
}

} // namespace

int ScreenShareFramePayload::headerSize()
{
  return c_headerBytes;
}

int ScreenShareFramePayload::encodedSize( const ScreenShareOperation& operation )
{
  return 1 + 4 + static_cast<int>( bodyOf( operation ).size() );
}

QByteArray ScreenShareFramePayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  prepare( stream );
  const auto count = static_cast<quint16>( std::min<qsizetype>( m_operations.size(), 0xFFFF ) );
  stream << c_formatVersion << m_frameSeq << m_flags << m_partIndex << m_width << m_height << m_cursorX << m_cursorY << count;
  for( quint16 index = 0; index < count; ++index )
  {
    const ScreenShareOperation& operation = m_operations.at( index );
    const QByteArray body = bodyOf( operation );
    stream << static_cast<quint8>( operation.kind ) << static_cast<quint32>( body.size() );
    stream.writeRawData( body.constData(), static_cast<int>( body.size() ) );
  }
  return bytes;
}

ScreenShareFramePayload ScreenShareFramePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QDataStream stream( bytes );
  prepare( stream );
  quint8 version = 0;
  ScreenShareFramePayload payload;
  quint16 count = 0;
  stream >> version >> payload.m_frameSeq >> payload.m_flags >> payload.m_partIndex >> payload.m_width >> payload.m_height
         >> payload.m_cursorX >> payload.m_cursorY >> count;
  Q_UNUSED( version ) // every field here is format 1's; a later format's own come after the operations, gated by it
  if( stream.status() != QDataStream::Ok )
    return ScreenShareFramePayload();

  payload.m_operations.reserve( std::min<int>( count, static_cast<int>( bytes.size() / 5 ) ) );
  for( quint16 index = 0; index < count; ++index )
  {
    quint8 kind = 0;
    quint32 length = 0;
    stream >> kind >> length;
    if( stream.status() != QDataStream::Ok || length > static_cast<quint32>( bytes.size() ) )
      return ScreenShareFramePayload();
    QByteArray body( static_cast<qsizetype>( length ), Qt::Uninitialized );
    if( stream.readRawData( body.data(), static_cast<int>( length ) ) != static_cast<int>( length ) )
      return ScreenShareFramePayload();
    if( kind >= static_cast<quint8>( ScreenShareOperation::Kind::NumKinds ) )
    {
      ++payload.m_skippedOperations; // a newer sharer's kind: its length lets the rest be read
      continue;
    }
    ScreenShareOperation operation;
    switch( readBody( static_cast<ScreenShareOperation::Kind>( kind ), body, &operation ) )
    {
    case BodyRead::Read:
      payload.m_operations.append( operation );
      break;
    case BodyRead::Skipped:
      ++payload.m_skippedOperations;
      break;
    case BodyRead::Broken:
      return ScreenShareFramePayload();
    }
  }
  if( ok != nullptr )
    *ok = true;
  return payload;
}
