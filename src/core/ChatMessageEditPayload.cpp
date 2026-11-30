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

#include "ChatMessageEditPayload.h"
#include "WireText.h"

#include <QDataStream>
#include <QIODevice>
#include <QTimeZone>

#include <algorithm>

namespace
{
/**
 * Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning.
 */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;
constexpr qint64 c_noTimestampMarker = 0;

/** The flags byte: the group's uuid follows the message's. */
constexpr quint8 c_flagGroupUuid = 0x01;
/** The flags byte: the text is UTF-16 big-endian; clear, UTF-8 (WireText). */
constexpr quint8 c_flagTextUtf16 = 0x02;
}

ChatMessageEditPayload::ChatMessageEditPayload( const QUuid& message_uuid, const QUuid& group_uuid, const QString& text, const QDateTime& edited_at )
  : m_messageUuid( message_uuid )
  , m_groupUuid( group_uuid )
  , m_text( text )
  , m_editedAt( edited_at )
{
}

QByteArray ChatMessageEditPayload::toByteArray() const
{
  bool text_is_utf16 = false;
  const QByteArray text_bytes = WireText::encode( m_text, &text_is_utf16 );
  const quint8 flags = ( m_groupUuid.isNull() ? 0 : c_flagGroupUuid ) | ( text_is_utf16 ? c_flagTextUtf16 : 0 );

  QByteArray bytes;
  bytes.reserve( 64 + text_bytes.size() );
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << flags << m_messageUuid;
  if( !m_groupUuid.isNull() )
    stream << m_groupUuid;
  stream << text_bytes
         << ( m_editedAt.isValid() ? m_editedAt.toMSecsSinceEpoch() : c_noTimestampMarker );

  const qsizetype mention_count = std::min<qsizetype>( m_mentions.size(), ChatMention::c_maxMentions );
  stream << static_cast<quint16>( mention_count );
  for( qsizetype i = 0; i < mention_count; ++i )
    stream << m_mentions.at( i ).userUuid << m_mentions.at( i ).start << m_mentions.at( i ).length;

  return bytes;
}

ChatMessageEditPayload ChatMessageEditPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return ChatMessageEditPayload();

  ChatMessageEditPayload data;
  quint8 flags = 0;
  QByteArray text_bytes;
  qint64 edited_msecs = c_noTimestampMarker;
  quint16 mention_count = 0;
  stream >> flags >> data.m_messageUuid;
  if( ( flags & c_flagGroupUuid ) != 0 )
    stream >> data.m_groupUuid;
  stream >> text_bytes
         >> edited_msecs
         >> mention_count;
  // A malformed sequence decodes with U+FFFD, never a refusal (WireText); a mention it moves is dropped below.
  data.m_text = WireText::decode( text_bytes, ( flags & c_flagTextUtf16 ) != 0 );
  // **No stamp, no edit**: two edits are ordered by it alone.
  if( stream.status() != QDataStream::Ok || data.m_messageUuid.isNull() || edited_msecs == c_noTimestampMarker )
    return ChatMessageEditPayload();

  // Every entry is read, so a truncated list still fails as a truncated
  // stream; past the cap, or out of the text, an entry is dropped and the
  // edit stands -- as ChatMessagePayload reads a message's mentions.
  for( quint16 i = 0; i < mention_count; ++i )
  {
    ChatMention mention;
    stream >> mention.userUuid >> mention.start >> mention.length;
    if( stream.status() != QDataStream::Ok )
      return ChatMessageEditPayload();
    if( data.m_mentions.size() < ChatMention::c_maxMentions && mention.fitsText( data.m_text ) )
      data.m_mentions.append( mention );
  }

  data.m_editedAt = QDateTime::fromMSecsSinceEpoch( edited_msecs, QTimeZone::UTC );

  if( ok != nullptr )
    *ok = true;

  return data;
}
