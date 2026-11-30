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


#include "CompactTextPayload.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Format revision: fields are only ever appended. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

} // anonymous namespace

CompactTextPayload::CompactTextPayload( quint32 message_id, quint32 sent_at_secs, const QString& text )
 : m_messageId( message_id ),
   m_sentAtSecs( sent_at_secs ),
   m_text( text )
{
}

QByteArray CompactTextPayload::toByteArray() const
{
  const QByteArray utf8 = m_text.toUtf8();
  if( utf8.size() > c_maxTextBytes )
    return QByteArray();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << c_formatVersion << m_messageId << m_sentAtSecs << static_cast<quint16>( utf8.size() );
  stream.writeRawData( utf8.constData(), static_cast<int>( utf8.size() ) );
  return bytes;
}

CompactTextPayload CompactTextPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  CompactTextPayload payload;
  quint16 length = 0;
  stream >> version >> payload.m_messageId >> payload.m_sentAtSecs >> length;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return CompactTextPayload();

  QByteArray utf8( length, Qt::Uninitialized );
  if( stream.readRawData( utf8.data(), length ) != length )
    return CompactTextPayload();
  payload.m_text = QString::fromUtf8( utf8 );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
