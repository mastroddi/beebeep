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

#include "ChatMessageReceiptPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** A QUuid on the wire: 16 bytes. */
constexpr qsizetype c_uuidSize = 16;
}

ChatMessageReceiptPayload::ChatMessageReceiptPayload( const QUuid& message_uuid )
  : m_messageUuids{ message_uuid }
{
}

ChatMessageReceiptPayload::ChatMessageReceiptPayload( QList<QUuid> message_uuids )
  : m_messageUuids( std::move( message_uuids ) )
{
  Q_ASSERT( m_messageUuids.size() <= c_maxMessageUuids );
}

QByteArray ChatMessageReceiptPayload::toByteArray() const
{
  Q_ASSERT( m_messageUuids.size() <= c_maxMessageUuids );
  const qsizetype count = std::min<qsizetype>( m_messageUuids.size(), c_maxMessageUuids );

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion
         << static_cast<quint16>( count );
  for( qsizetype i = 0; i < count; ++i )
    stream << m_messageUuids.at( i );

  return bytes;
}

ChatMessageReceiptPayload ChatMessageReceiptPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint16 count = 0;
  stream >> version >> count;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessageReceiptPayload();

  // **Checked before any list exists**: the count is the peer's word, and
  // only the bytes that are there can back it.
  const qsizetype bytes_left = bytes.size() - stream.device()->pos();
  if( count == 0 || count > c_maxMessageUuids || count * c_uuidSize > bytes_left )
    return ChatMessageReceiptPayload();

  ChatMessageReceiptPayload data;
  data.m_messageUuids.reserve( count );
  for( quint16 i = 0; i < count; ++i )
  {
    QUuid message_uuid;
    stream >> message_uuid;
    data.m_messageUuids.append( message_uuid );
  }

  if( stream.status() != QDataStream::Ok )
    return ChatMessageReceiptPayload();

  if( ok != nullptr )
    *ok = true;

  return data;
}
