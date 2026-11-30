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


#include "PluginSessionControlPayload.h"
#include "WireString.h"

#include <QDataStream>
#include <QHostAddress>
#include <QIODevice>

#include <algorithm>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/**
 * The participants a payload keeps: a card table seats four, a whiteboard a room. The writer sends at most this many;
 * **deliberately a later writer's longer list is read past, never refused** -- the first ones are kept, the rest read and
 * dropped, so a durable Start is answered instead of re-posted for ever. Only a truncated stream ends the loop.
 */
constexpr qint32 c_maxParticipants = 256;

/** The live-channel endpoints a payload keeps, one per address of the sender's machine: written and read past as the participants. */
constexpr qint32 c_maxLiveChannelEndpoints = 16;

/** The one size a direction key has (AES-256-GCM): a key is empty or exactly this long, anything else is refused before it is kept. */
constexpr qsizetype c_liveChannelDirectionKeyBytes = 32;
}

QString PluginSessionControlPayload::actionToString( Action action )
{
  switch( action )
  {
  case Action::End: return QStringLiteral( "End" );
  case Action::Ack: return QStringLiteral( "Ack" );
  case Action::Start: return QStringLiteral( "Start" );
  case Action::NumActions: break;
  }
  return QString();
}

QString PluginSessionControlPayload::reasonToString( Reason reason )
{
  switch( reason )
  {
  case Reason::None: return QStringLiteral( "None" );
  case Reason::Declined: return QStringLiteral( "Declined" );
  case Reason::Busy: return QStringLiteral( "Busy" );
  case Reason::Unavailable: return QStringLiteral( "Unavailable" );
  case Reason::Expired: return QStringLiteral( "Expired" );
  case Reason::Ended: return QStringLiteral( "Ended" );
  case Reason::Error: return QStringLiteral( "Error" );
  case Reason::NotHere: return QStringLiteral( "NotHere" );
  case Reason::NoMicrophone: return QStringLiteral( "NoMicrophone" );
  case Reason::NumReasons: break;
  }
  return QString();
}

QByteArray PluginSessionControlPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qint32 participant_count = static_cast<qint32>( std::min<qsizetype>( m_participants.size(), c_maxParticipants ) );
  const qint32 endpoint_count = static_cast<qint32>( std::min<qsizetype>( m_liveChannelEndpoints.size(), c_maxLiveChannelEndpoints ) );
  stream << c_formatVersion << m_sessionId << m_rawAction << m_chatId
         << participant_count;
  for( const QUuid& participant : m_participants.first( participant_count ) )
    stream << participant;

  stream << m_rawReason << endpoint_count;
  for( const NetworkAddress& endpoint : m_liveChannelEndpoints.first( endpoint_count ) )
  {
    WireString::writeAddress( stream, endpoint.hostAddress() );
    stream << endpoint.hostPort();
  }

  stream << m_liveChannelDirectionKey << m_ackedSequence << m_liveChannelFormat << m_ackBitmap << m_liveChannelReceiverId;
  return bytes;
}

PluginSessionControlPayload PluginSessionControlPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return PluginSessionControlPayload();

  PluginSessionControlPayload payload;
  qint32 participant_count = 0;
  stream >> payload.m_sessionId >> payload.m_rawAction >> payload.m_chatId
         >> participant_count;
  if( stream.status() != QDataStream::Ok || participant_count < 0 )
    return PluginSessionControlPayload();

  // Past the bound the entries are read and dropped: only a truncated stream ends the loop, never the count alone.
  payload.m_participants.reserve( std::min( participant_count, c_maxParticipants ) );
  for( qint32 i = 0; i < participant_count; ++i )
  {
    QUuid participant;
    stream >> participant;
    if( stream.status() != QDataStream::Ok )
      return PluginSessionControlPayload();
    if( payload.m_participants.size() < c_maxParticipants )
      payload.m_participants.append( participant );
  }

  qint32 endpoint_count = 0;
  stream >> payload.m_rawReason >> endpoint_count;
  if( stream.status() != QDataStream::Ok || endpoint_count < 0 )
    return PluginSessionControlPayload();

  payload.m_liveChannelEndpoints.reserve( std::min( endpoint_count, c_maxLiveChannelEndpoints ) );
  for( qint32 i = 0; i < endpoint_count; ++i )
  {
    const QHostAddress host_address = WireString::readAddress( stream );
    quint16 host_port = 0;
    stream >> host_port;
    if( stream.status() != QDataStream::Ok )
      return PluginSessionControlPayload();
    if( payload.m_liveChannelEndpoints.size() < c_maxLiveChannelEndpoints )
      payload.m_liveChannelEndpoints.append( NetworkAddress( host_address, host_port ) );
  }

  stream >> payload.m_liveChannelDirectionKey;
  if( stream.status() != QDataStream::Ok
      || ( !payload.m_liveChannelDirectionKey.isEmpty() && payload.m_liveChannelDirectionKey.size() != c_liveChannelDirectionKeyBytes ) )
    return PluginSessionControlPayload();

  stream >> payload.m_ackedSequence;
  if( stream.status() != QDataStream::Ok )
    return PluginSessionControlPayload();

  stream >> payload.m_liveChannelFormat;
  if( stream.status() != QDataStream::Ok )
    return PluginSessionControlPayload();

  stream >> payload.m_ackBitmap;
  if( stream.status() != QDataStream::Ok )
    return PluginSessionControlPayload();

  stream >> payload.m_liveChannelReceiverId;
  if( stream.status() != QDataStream::Ok )
    return PluginSessionControlPayload();

  if( ok != nullptr )
    *ok = true;
  return payload;
}
