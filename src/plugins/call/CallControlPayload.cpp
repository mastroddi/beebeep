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

#include "CallControlPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/**
 * An identifier in UTF-8 after one length byte, cut at a character boundary: the core's WireString rule, written here
 * because a plugin links no core.
 */
void writeId( QDataStream& stream, const QString& text )
{
  QByteArray bytes = text.toUtf8();
  qsizetype size = std::min<qsizetype>( bytes.size(), 255 );
  while( size < bytes.size() && size > 0 && ( static_cast<quint8>( bytes.at( size ) ) & 0xC0 ) == 0x80 )
    --size;
  stream << static_cast<quint8>( size );
  stream.writeRawData( bytes.constData(), static_cast<int>( size ) );
}

QString readId( QDataStream& stream )
{
  quint8 size = 0;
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


CallControlPayload CallControlPayload::hello( const QString& codec, int frame_msecs, const QString& processor )
{
  CallControlPayload payload;
  payload.m_kind = Kind::Hello;
  payload.m_codec = codec;
  payload.m_frameMsecs = frame_msecs;
  payload.m_processor = processor;
  return payload;
}

CallControlPayload CallControlPayload::mute( bool on )
{
  CallControlPayload payload;
  payload.m_kind = Kind::Mute;
  payload.m_on = on;
  return payload;
}

CallControlPayload CallControlPayload::hold( bool on )
{
  CallControlPayload payload;
  payload.m_kind = Kind::Hold;
  payload.m_on = on;
  return payload;
}

CallControlPayload CallControlPayload::floor( bool taken, quint16 burst_id )
{
  CallControlPayload payload;
  payload.m_kind = Kind::Floor;
  payload.m_on = taken;
  payload.m_burstId = burst_id;
  return payload;
}

CallControlPayload CallControlPayload::stats( quint32 received, quint32 lost, quint32 late, quint32 concealed, quint16 target_msecs )
{
  CallControlPayload payload;
  payload.m_kind = Kind::Stats;
  payload.m_received = received;
  payload.m_lost = lost;
  payload.m_late = late;
  payload.m_concealed = concealed;
  payload.m_targetMsecs = target_msecs;
  return payload;
}

CallControlPayload CallControlPayload::withEcho( int heard_frame_msecs, bool heard_muted, bool heard_on_hold ) const
{
  CallControlPayload payload = *this;
  payload.m_heardFrameMsecs = heard_frame_msecs;
  payload.m_heardMuted = heard_muted;
  payload.m_heardOnHold = heard_on_hold;
  return payload;
}

QByteArray CallControlPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  stream << c_formatVersion << static_cast<quint8>( m_kind );
  switch( m_kind )
  {
  case Kind::Hello:
    writeId( stream, m_codec );
    stream << static_cast<qint32>( m_frameMsecs );
    writeId( stream, m_processor );
    break;
  case Kind::Mute:
  case Kind::Hold:
    stream << m_on;
    break;
  case Kind::Stats:
    stream << m_received << m_lost << m_late << m_concealed << m_targetMsecs;
    // The echo, always written.
    stream << static_cast<qint32>( m_heardFrameMsecs ) << m_heardMuted << m_heardOnHold;
    break;
  case Kind::Floor:
    stream << m_on << m_burstId;
    break;
  case Kind::NumKinds:
    break;
  }
  return bytes;
}

CallControlPayload CallControlPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;
  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  quint8 version = 0;
  quint8 kind = 0;
  stream >> version >> kind;
  if( stream.status() != QDataStream::Ok || kind >= static_cast<quint8>( Kind::NumKinds ) )
    return CallControlPayload();

  // A later format's own fields come after these, gated by its version.
  CallControlPayload payload;
  payload.m_kind = static_cast<Kind>( kind );
  switch( payload.m_kind )
  {
  case Kind::Hello:
  {
    qint32 frame_msecs = 0;
    payload.m_codec = readId( stream );
    stream >> frame_msecs;
    payload.m_processor = readId( stream );
    payload.m_frameMsecs = frame_msecs;
    break;
  }
  case Kind::Mute:
  case Kind::Hold:
    payload.m_on = readFlag( stream );
    break;
  case Kind::Stats:
    stream >> payload.m_received >> payload.m_lost >> payload.m_late >> payload.m_concealed >> payload.m_targetMsecs;
    {
      qint32 heard_frame_msecs = 0;
      stream >> heard_frame_msecs;
      payload.m_heardMuted = readFlag( stream );
      payload.m_heardOnHold = readFlag( stream );
      payload.m_heardFrameMsecs = heard_frame_msecs;
    }
    break;
  case Kind::Floor:
    payload.m_on = readFlag( stream );
    stream >> payload.m_burstId;
    break;
  case Kind::NumKinds:
    break;
  }
  if( stream.status() != QDataStream::Ok )
    return CallControlPayload();
  if( ok )
    *ok = true;
  return payload;
}
