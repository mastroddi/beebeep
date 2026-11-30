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

#include "ChatMessageReadRequestPayload.h"
#include "WireList.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
}

ChatMessageReadRequestPayload::ChatMessageReadRequestPayload( const QUuid& chat_uuid, const QList<QUuid>& message_uuids )
  : m_chatUuid( chat_uuid )
  , m_messageUuids( message_uuids )
{
}

QByteArray ChatMessageReadRequestPayload::toByteArray() const
{
  Q_ASSERT( m_messageUuids.size() <= c_maxMessageUuids ); // inPieces() is the way a longer list leaves
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_chatUuid << m_messageUuids;

  return bytes;
}

ChatMessageReadRequestPayload ChatMessageReadRequestPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessageReadRequestPayload();

  ChatMessageReadRequestPayload data;
  stream >> data.m_chatUuid;
  data.m_messageUuids = WireList::readUuids( stream, c_maxMessageUuids ); // never stream >> QList: see WireList

  if( stream.status() != QDataStream::Ok )
    return ChatMessageReadRequestPayload();

  if( ok != nullptr )
    *ok = true;

  return data;
}

QList<ChatMessageReadRequestPayload> ChatMessageReadRequestPayload::inPieces( const QUuid& chat_uuid, const QList<QUuid>& message_uuids )
{
  if( message_uuids.isEmpty() )
    return { ChatMessageReadRequestPayload( chat_uuid, message_uuids ) };
  QList<ChatMessageReadRequestPayload> pieces;
  for( qsizetype from = 0; from < message_uuids.size(); from += c_maxMessageUuids )
    pieces.append( ChatMessageReadRequestPayload( chat_uuid, message_uuids.mid( from, c_maxMessageUuids ) ) );
  return pieces;
}
