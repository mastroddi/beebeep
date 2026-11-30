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

#include "IdentityCardsPayload.h"

#include "IdentityCardPayload.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** As many as one request can name. */
constexpr qint32 c_maxCards = 4096;

/** An eighth of the 8 MiB frame: room for the message, the envelope and a relay hop's own around it. */
constexpr qsizetype c_maxAnswerBytes = 1024 * 1024;

/** What one card costs inside an answer besides its bytes: its length prefix. */
constexpr qsizetype c_cardPrefixBytes = 4;

/**
 * A card is about 220 bytes for a 15-character name and stays under 500 at the longest name. 16 KiB leaves room for
 * whatever a later card appends (a post-quantum key and its signature among them); the answer's own byte budget bounds
 * the total.
 */
constexpr quint32 c_maxCardBytes = 16 * 1024;

} // anonymous namespace

IdentityCardsPayload::IdentityCardsPayload( const QList<QByteArray>& cards )
 : m_cards( cards )
{
}

bool IdentityCardsPayload::carriesOnlyOwnCardOf( const QByteArray& payload_bytes, const QUuid& owner_uuid, bool verify_signature )
{
  bool ok = false;
  const IdentityCardsPayload cards = fromByteArray( payload_bytes, &ok );
  if( !ok || cards.cards().size() != 1 || cards.skippedCards() != 0 )
    return false;
  const IdentityCardPayload card = IdentityCardPayload::fromByteArray( cards.cards().constFirst(), &ok );
  return ok && !owner_uuid.isNull() && card.uuid() == owner_uuid && ( !verify_signature || card.verifySelf() );
}

qsizetype IdentityCardsPayload::maxCards() noexcept
{
  return c_maxCards;
}

qsizetype IdentityCardsPayload::maxCardBytes() noexcept
{
  return c_maxCardBytes;
}

qsizetype IdentityCardsPayload::maxAnswerBytes() noexcept
{
  return c_maxAnswerBytes;
}

QList<QList<QByteArray>> IdentityCardsPayload::splitUnderBudget( const QList<QByteArray>& cards, qsizetype budget_bytes )
{
  QList<QList<QByteArray>> answers{ QList<QByteArray>() };
  qsizetype answer_bytes = 0;
  for( const QByteArray& card : cards )
  {
    const qsizetype card_bytes = card.size() + c_cardPrefixBytes;
    const bool full = answers.last().size() >= c_maxCards || ( !answers.last().isEmpty() && answer_bytes + card_bytes > budget_bytes );
    if( full )
    {
      answers.append( QList<QByteArray>() );
      answer_bytes = 0;
    }
    answers.last().append( card );
    answer_bytes += card_bytes;
  }
  return answers;
}

QByteArray IdentityCardsPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qint32 count = static_cast<qint32>( std::min<qsizetype>( m_cards.size(), c_maxCards ) );
  stream << c_formatVersion << count;
  for( qint32 i = 0; i < count; ++i )
  {
    // Written as the reader reads it: the length, then the bytes -- never QByteArray's own operator, which marks a null array apart.
    const QByteArray& card = m_cards.at( i );
    stream << static_cast<quint32>( card.size() );
    stream.writeRawData( card.constData(), static_cast<int>( card.size() ) );
  }

  return bytes;
}

IdentityCardsPayload IdentityCardsPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return IdentityCardsPayload();

  qint32 count = 0;
  stream >> count;
  if( stream.status() != QDataStream::Ok || count < 0 || count > c_maxCards )
    return IdentityCardsPayload();

  QList<QByteArray> cards;
  cards.reserve( count );
  int skipped = 0;
  for( qint32 i = 0; i < count; ++i )
  {
    // The length prefix read and checked before the bytes, so a hostile one allocates nothing.
    quint32 card_size = 0;
    stream >> card_size;
    if( stream.status() != QDataStream::Ok || card_size > static_cast<quint32>( stream.device()->bytesAvailable() ) )
      return IdentityCardsPayload();
    // **A card over the cap is skipped, never the answer**: the other cards in it are still somebody's.
    if( card_size > c_maxCardBytes )
    {
      if( stream.skipRawData( static_cast<int>( card_size ) ) != static_cast<int>( card_size ) )
        return IdentityCardsPayload();
      ++skipped;
      continue;
    }
    QByteArray card( static_cast<qsizetype>( card_size ), Qt::Uninitialized );
    if( stream.readRawData( card.data(), static_cast<int>( card_size ) ) != static_cast<int>( card_size ) )
      return IdentityCardsPayload();
    cards.append( card );
  }

  if( stream.status() != QDataStream::Ok )
    return IdentityCardsPayload();

  if( ok != nullptr )
    *ok = true;

  IdentityCardsPayload payload( cards );
  payload.m_skippedCards = skipped;
  return payload;
}
