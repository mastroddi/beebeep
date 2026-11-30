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

#include "ChatPollBlock.h"
#include "TextRules.h"
#include "WireFlags.h"
#include "WireText.h"

#include <QDataStream>
#include <QIODevice>
#include <QStringEncoder>
#include <QTimeZone>

#include <algorithm>
#include <limits>

namespace
{
/** The block's own format. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;
constexpr qint64 c_noTimestampMarker = 0;
/** The flags byte: set when every answer's bytes are UTF-16 BE, clear for UTF-8 -- one choice for the block, the shorter in total. */
constexpr quint8 c_flagAnswersUtf16 = 0x01;

/** An answer's bytes in the block's encoding, at most what a quint16 length holds (a clean answer is far below). */
QByteArray answerBytes( const QString& answer, bool utf16 )
{
  QByteArray bytes = utf16 ? QStringEncoder( QStringConverter::Utf16BE, QStringConverter::Flag::Stateless ).encode( answer ) : answer.toUtf8();
  if( bytes.size() > std::numeric_limits<quint16>::max() )
    bytes.truncate( utf16 ? std::numeric_limits<quint16>::max() - 1 : std::numeric_limits<quint16>::max() );
  return bytes;
}
}

QByteArray ChatPollBlock::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  // The answers in the shorter of UTF-8 and UTF-16 for the whole block (WireText's rule, one flag bit), each after a
  // two-byte length.
  const qsizetype answer_count = std::min<qsizetype>( answers.size(), c_maxAnswers );
  qsizetype utf8_total = 0;
  qsizetype utf16_total = 0;
  for( qsizetype i = 0; i < answer_count; ++i )
  {
    utf8_total += answers.at( i ).toUtf8().size();
    utf16_total += answers.at( i ).size() * 2;
  }
  const bool utf16 = utf16_total < utf8_total;
  stream << c_formatVersion << static_cast<quint8>( utf16 ? c_flagAnswersUtf16 : 0 ) << static_cast<quint8>( answer_count );
  for( qsizetype i = 0; i < answer_count; ++i )
  {
    const QByteArray answer_bytes = answerBytes( answers.at( i ), utf16 );
    stream << static_cast<quint16>( answer_bytes.size() );
    stream.writeRawData( answer_bytes.constData(), static_cast<int>( answer_bytes.size() ) );
  }
  stream << multipleAnswers << ( closedAt.isValid() ? closedAt.toMSecsSinceEpoch() : c_noTimestampMarker );
  ChatPollBallot::writeList( stream, closedAt.isValid() ? ballots : QList<ChatPollBallot>() );
  // A presence byte first: a poll stored before its holders, sent again, still names none.
  const qsizetype holder_count = holdersKnown ? std::min<qsizetype>( holders.size(), std::numeric_limits<quint16>::max() ) : 0;
  stream << holdersKnown << static_cast<quint16>( holder_count );
  for( qsizetype i = 0; i < holder_count; ++i )
    stream << holders.at( i );
  ChatPollElector::writeRecord( stream, closedAt.isValid() && recordKnown, electors );
  return bytes;
}

ChatPollBlock ChatPollBlock::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint8 flags = 0;
  quint8 answer_count = 0;
  stream >> version >> flags >> answer_count;
  if( stream.status() != QDataStream::Ok || version < 1 || answer_count < 2 || answer_count > c_maxAnswers )
    return ChatPollBlock();

  ChatPollBlock block;
  for( quint8 i = 0; i < answer_count; ++i )
  {
    quint16 size = 0;
    stream >> size;
    QByteArray answer_bytes( size, Qt::Uninitialized );
    if( stream.status() != QDataStream::Ok || stream.readRawData( answer_bytes.data(), size ) != size )
      return ChatPollBlock(); // truncated
    block.answers.append( TextRules::cleanSingleLine( WireText::decode( answer_bytes, ( flags & c_flagAnswersUtf16 ) != 0 ), c_maxAnswerLength ) );
  }
  qint64 closed_msecs = c_noTimestampMarker;
  block.multipleAnswers = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's
  stream >> closed_msecs;
  if( stream.status() != QDataStream::Ok )
    return ChatPollBlock();

  bool ballots_ok = false;
  block.ballots = ChatPollBallot::readList( stream, &ballots_ok );
  if( !ballots_ok )
    return ChatPollBlock();
  bool holders_known = false;
  quint16 holder_count = 0;
  holders_known = WireFlags::readFirstBit( stream );
  stream >> holder_count;
  for( quint16 i = 0; i < holder_count && stream.status() == QDataStream::Ok; ++i )
  {
    QUuid holder_uuid;
    stream >> holder_uuid;
    if( !holder_uuid.isNull() )
      block.holders.append( holder_uuid );
  }
  if( stream.status() != QDataStream::Ok )
    return ChatPollBlock(); // truncated
  block.holdersKnown = holders_known;
  if( !holders_known )
    block.holders.clear();

  bool record_ok = false;
  block.electors = ChatPollElector::readRecord( stream, &block.recordKnown, &record_ok );
  if( !record_ok )
    return ChatPollBlock(); // truncated
  if( closed_msecs == c_noTimestampMarker )
  {
    block.electors.clear(); // an open poll has no record yet
    block.recordKnown = false;
  }
  if( closed_msecs != c_noTimestampMarker )
    block.closedAt = QDateTime::fromMSecsSinceEpoch( closed_msecs, QTimeZone::UTC );
  else
    block.ballots.clear(); // an open poll's votes never travel in the block

  if( ok != nullptr )
    *ok = true;
  return block;
}
