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

#include "CallVoicePayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

bool CallVoicePayload::looksLikeVoice( const QByteArray& bytes ) noexcept
{
  return !bytes.isEmpty() && static_cast<quint8>( bytes.at( 0 ) ) == c_magic;
}

QByteArray CallVoicePayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  // An empty frame is written as length 0 where it stands: its place is its sequence and its time.
  const int count = std::min( static_cast<int>( frames.size() ), c_maxFramesSent );
  stream << c_magic << c_version << burstId << sequence << timestampMsecs << frameMsecs << quint8( last ? 1 : 0 ) << mediaPrefix << quint8( count );
  for( int index = 0; index < count; ++index )
  {
    const QByteArray& frame = frames.at( index );
    stream << quint16( frame.size() );
    stream.writeRawData( frame.constData(), static_cast<int>( frame.size() ) );
  }
  return bytes;
}

CallVoicePayload CallVoicePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok )
    *ok = false;
  QDataStream stream( bytes );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream.setByteOrder( QDataStream::BigEndian );
  quint8 magic = 0;
  quint8 version = 0;
  quint8 flags = 0;
  quint8 count = 0;
  CallVoicePayload payload;
  stream >> magic >> version;
  if( stream.status() != QDataStream::Ok || magic != c_magic || version < c_oldestReadableVersion )
    return CallVoicePayload();
  stream >> payload.burstId >> payload.sequence >> payload.timestampMsecs >> payload.frameMsecs >> flags >> payload.mediaPrefix >> count;
  if( stream.status() != QDataStream::Ok || payload.frameMsecs == 0 || count > c_maxFrames )
    return CallVoicePayload();
  payload.last = ( flags & 0x01 ) != 0;
  for( int index = 0; index < count; ++index )
  {
    quint16 length = 0;
    stream >> length;
    if( stream.status() != QDataStream::Ok || length > c_maxFrameBytes )
      return CallVoicePayload();
    if( length == 0 )
    {
      payload.frames.append( QByteArray() ); // a gap at its place: the frames after it keep their sequence and time
      continue;
    }
    QByteArray frame( length, Qt::Uninitialized );
    if( stream.readRawData( frame.data(), length ) != length )
      return CallVoicePayload();
    payload.frames.append( frame );
  }
  if( ok )
    *ok = true;
  return payload;
}
