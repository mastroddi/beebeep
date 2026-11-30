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

#include "ChatMessageReactionPayload.h"
#include "WireString.h"
#include "ChatMessageReaction.h"

#include <QDataStream>
#include <QIODevice>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
constexpr qint64 c_noTimestampMarker = 0;
}

ChatMessageReactionPayload::ChatMessageReactionPayload( const QUuid& message_uuid, const QUuid& group_uuid, const QString& emoji, const QDateTime& timestamp )
  : m_messageUuid( message_uuid )
  , m_groupUuid( group_uuid )
  , m_emoji( emoji )
  , m_timestamp( timestamp )
{
}

QByteArray ChatMessageReactionPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qint64 timestamp_msecs = m_timestamp.isValid() ? m_timestamp.toMSecsSinceEpoch() : c_noTimestampMarker;

  stream << c_formatVersion << m_messageUuid << m_groupUuid;
  WireString::writeId( stream, m_emoji );
  stream << timestamp_msecs;

  return bytes;
}

ChatMessageReactionPayload ChatMessageReactionPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessageReactionPayload();

  ChatMessageReactionPayload data;
  qint64 timestamp_msecs = c_noTimestampMarker;

  stream >> data.m_messageUuid >> data.m_groupUuid;
  data.m_emoji = WireString::readId( stream );
  stream >> timestamp_msecs;

  if( stream.status() != QDataStream::Ok || data.m_messageUuid.isNull() )
    return ChatMessageReactionPayload();

  // A removal carries an empty emoji on purpose; anything else must pass
  // the same sanity bound the UI/console side applies before sending.
  if( !data.m_emoji.isEmpty() && !ChatMessageReaction::isValidEmoji( data.m_emoji ) )
    return ChatMessageReactionPayload();

  if( timestamp_msecs != c_noTimestampMarker )
    data.m_timestamp = QDateTime::fromMSecsSinceEpoch( timestamp_msecs );

  if( ok != nullptr )
    *ok = true;

  return data;
}
