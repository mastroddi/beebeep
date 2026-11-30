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

#include "ChatPollClosePayload.h"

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

ChatPollClosePayload::ChatPollClosePayload( const QUuid& message_uuid, const QUuid& group_uuid, const QDateTime& closed_at, const QList<ChatPollBallot>& ballots,
                                            const QList<ChatPollElector>& electors, bool record_known )
  : m_messageUuid( message_uuid )
  , m_groupUuid( group_uuid )
  , m_closedAt( closed_at )
  , m_ballots( ballots )
  , m_electors( record_known ? electors : QList<ChatPollElector>() )
  , m_recordKnown( record_known )
{
}

QByteArray ChatPollClosePayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_messageUuid << m_groupUuid << ( m_closedAt.isValid() ? m_closedAt.toMSecsSinceEpoch() : c_noTimestampMarker );
  ChatPollBallot::writeList( stream, m_ballots );
  ChatPollElector::writeRecord( stream, m_recordKnown, m_electors );
  return bytes;
}

ChatPollClosePayload ChatPollClosePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatPollClosePayload();

  ChatPollClosePayload data;
  qint64 closed_msecs = c_noTimestampMarker;
  stream >> data.m_messageUuid >> data.m_groupUuid >> closed_msecs;
  if( stream.status() != QDataStream::Ok || data.m_messageUuid.isNull() || closed_msecs == c_noTimestampMarker )
    return ChatPollClosePayload();

  bool ballots_ok = false;
  data.m_ballots = ChatPollBallot::readList( stream, &ballots_ok );
  if( !ballots_ok )
    return ChatPollClosePayload();
  bool record_ok = false;
  data.m_electors = ChatPollElector::readRecord( stream, &data.m_recordKnown, &record_ok );
  if( !record_ok )
    return ChatPollClosePayload(); // truncated

  data.m_closedAt = QDateTime::fromMSecsSinceEpoch( closed_msecs, QTimeZone::UTC );
  if( ok != nullptr )
    *ok = true;
  return data;
}
