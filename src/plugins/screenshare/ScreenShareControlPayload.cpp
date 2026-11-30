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


#include "ScreenShareControlPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/**
 * A name in UTF-8 after two length bytes, cut at a character boundary: the core's WireString rule, written here
 * because a plugin links no core.
 */
void writeName( QDataStream& stream, const QString& text )
{
  QByteArray bytes = text.toUtf8();
  qsizetype size = std::min<qsizetype>( bytes.size(), 65535 );
  while( size < bytes.size() && size > 0 && ( static_cast<quint8>( bytes.at( size ) ) & 0xC0 ) == 0x80 )
    --size;
  stream << static_cast<quint16>( size );
  stream.writeRawData( bytes.constData(), static_cast<int>( size ) );
}

QString readName( QDataStream& stream )
{
  quint16 size = 0;
  stream >> size;
  QByteArray bytes( size, Qt::Uninitialized );
  if( stream.status() != QDataStream::Ok || stream.readRawData( bytes.data(), size ) != size )
  {
    stream.setStatus( QDataStream::ReadPastEnd );
    return QString();
  }
  return QString::fromUtf8( bytes );
}

/**
 * @brief Bit 0 of the next byte: a yes/no field whose other seven bits are a later build's.
 *
 * **Never `stream >> bool`**: QDataStream reads any non-zero byte as true, so another bit set beside a false would read as true.
 */
bool readFlag( QDataStream& stream )
{
  quint8 flags = 0;
  stream >> flags;
  return ( flags & 0x01 ) != 0;
}

} // anonymous namespace


ScreenShareControlPayload ScreenShareControlPayload::offer( quint16 width, quint16 height, const QString& title )
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::Offer;
  payload.m_width = width;
  payload.m_height = height;
  payload.m_title = title;
  return payload;
}

ScreenShareControlPayload ScreenShareControlPayload::ready( quint32 codecs, quint32 cache_bytes )
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::Ready;
  payload.m_codecs = codecs;
  payload.m_cacheBytes = cache_bytes;
  return payload;
}

ScreenShareControlPayload ScreenShareControlPayload::frameAck( quint32 frame_seq, quint64 byte_offset )
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::FrameAck;
  payload.m_frameSeq = frame_seq;
  payload.m_byteOffset = byte_offset;
  return payload;
}

ScreenShareControlPayload ScreenShareControlPayload::keyframeRequest()
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::KeyframeRequest;
  return payload;
}

ScreenShareControlPayload ScreenShareControlPayload::stop( StopReason reason )
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::Stop;
  payload.m_reason = reason;
  return payload;
}

ScreenShareControlPayload ScreenShareControlPayload::pause( bool paused )
{
  ScreenShareControlPayload payload;
  payload.m_kind = Kind::Pause;
  payload.m_paused = paused;
  return payload;
}

QByteArray ScreenShareControlPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream << c_formatVersion << static_cast<quint8>( m_kind );
  switch( m_kind )
  {
  case Kind::Offer:
    stream << m_width << m_height;
    writeName( stream, m_title );
    break;
  case Kind::Ready:
    stream << m_codecs << m_cacheBytes;
    break;
  case Kind::FrameAck:
    stream << m_frameSeq << m_byteOffset;
    break;
  case Kind::KeyframeRequest:
    break;
  case Kind::Stop:
    stream << static_cast<quint8>( m_reason );
    break;
  case Kind::Pause:
    stream << m_paused;
    break;
  case Kind::NumKinds:
    break;
  }
  return bytes;
}

ScreenShareControlPayload ScreenShareControlPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  quint8 version = 0;
  quint8 kind = 0;
  stream >> version >> kind;
  Q_UNUSED( version ) // every field below is format 1's; a later format's own come after them, gated by it
  if( stream.status() != QDataStream::Ok || kind >= static_cast<quint8>( Kind::NumKinds ) )
    return ScreenShareControlPayload();

  ScreenShareControlPayload payload;
  payload.m_kind = static_cast<Kind>( kind );
  switch( payload.m_kind )
  {
  case Kind::Offer:
    stream >> payload.m_width >> payload.m_height;
    payload.m_title = readName( stream );
    break;
  case Kind::Ready:
    stream >> payload.m_codecs >> payload.m_cacheBytes;
    break;
  case Kind::FrameAck:
    stream >> payload.m_frameSeq >> payload.m_byteOffset;
    break;
  case Kind::KeyframeRequest:
    break;
  case Kind::Stop:
  {
    quint8 reason = 0;
    stream >> reason;
    // A newer side's reason is still a stop: read as the plain one, never a reason to lose the stop itself.
    payload.m_reason = reason < static_cast<quint8>( StopReason::NumStopReasons ) ? static_cast<StopReason>( reason ) : StopReason::User;
    break;
  }
  case Kind::Pause:
    payload.m_paused = readFlag( stream );
    break;
  case Kind::NumKinds:
    break;
  }
  if( stream.status() != QDataStream::Ok )
    return ScreenShareControlPayload();
  if( ok != nullptr )
    *ok = true;
  return payload;
}
