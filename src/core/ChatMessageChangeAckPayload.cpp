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

#include "ChatMessageChangeAckPayload.h"

#include <QDataStream>
#include <QIODevice>
#include <QTimeZone>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
constexpr qint64 c_noTimestampMarker = 0;
}

ChatMessageChangeAckPayload::ChatMessageChangeAckPayload( const QUuid& message_uuid, Kind kind, const QDateTime& stamp )
  : m_messageUuid( message_uuid )
  , m_kind( kind )
  , m_stamp( stamp )
{
}

QByteArray ChatMessageChangeAckPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << m_messageUuid
         << static_cast<quint8>( m_kind )
         << ( m_stamp.isValid() ? m_stamp.toMSecsSinceEpoch() : c_noTimestampMarker );

  return bytes;
}

ChatMessageChangeAckPayload ChatMessageChangeAckPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessageChangeAckPayload();

  ChatMessageChangeAckPayload data;
  quint8 kind_value = static_cast<quint8>( Kind::NumKinds );
  qint64 stamp_msecs = c_noTimestampMarker;
  stream >> data.m_messageUuid
         >> kind_value
         >> stamp_msecs;
  if( stream.status() != QDataStream::Ok || data.m_messageUuid.isNull() )
    return ChatMessageChangeAckPayload();

  data.m_kind = kind_value < static_cast<quint8>( Kind::NumKinds ) ? static_cast<Kind>( kind_value ) : Kind::NumKinds;
  if( stamp_msecs != c_noTimestampMarker )
    data.m_stamp = QDateTime::fromMSecsSinceEpoch( stamp_msecs, QTimeZone::UTC );

  if( ok != nullptr )
    *ok = true;

  return data;
}
