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


#include "CompactAckPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

} // anonymous namespace

CompactAckPayload::CompactAckPayload( const QList<quint32>& message_ids )
 : m_messageIds( message_ids )
{
}

QByteArray CompactAckPayload::toByteArray() const
{
  if( m_messageIds.size() > c_maxIds )
    return QByteArray();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << static_cast<quint8>( m_messageIds.size() );
  for( quint32 message_id : m_messageIds )
    stream << message_id;
  return bytes;
}

CompactAckPayload CompactAckPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint8 count = 0;
  stream >> version >> count;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return CompactAckPayload();

  CompactAckPayload payload;
  payload.m_messageIds.reserve( count );
  for( int i = 0; i < count; ++i )
  {
    quint32 message_id = 0;
    stream >> message_id;
    payload.m_messageIds.append( message_id );
  }
  if( stream.status() != QDataStream::Ok )
    return CompactAckPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}
