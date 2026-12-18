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

#include "CircleLinkToken.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator64>

#include <algorithm>
#include <cstring>

namespace
{
constexpr char c_label[] = "beebeep-circle-link-1";

[[nodiscard]] bool isKnownEnd( const QUuid& uuid, const QByteArray& key ) noexcept
{
  return !uuid.isNull() && !key.isEmpty();
}

/** @brief size random bytes from the system's generator. */
[[nodiscard]] QByteArray randomBytes( int size )
{
  QByteArray bytes( size, Qt::Uninitialized );
  QRandomGenerator64* random = QRandomGenerator64::system();
  for( int filled = 0; filled < size; filled += static_cast<int>( sizeof( quint64 ) ) )
  {
    const quint64 word = random->generate();
    std::memcpy( bytes.data() + filled, &word, static_cast<size_t>( std::min( size - filled, static_cast<int>( sizeof( word ) ) ) ) );
  }
  return bytes;
}
} // anonymous namespace

QByteArray CircleLinkToken::freshSalt()
{
  return randomBytes( c_saltSize );
}

QByteArray CircleLinkToken::of( const CircleName& circle, const QByteArray& salt, const QUuid& sender, const QByteArray& sender_key, const QUuid& receiver,
                                const QByteArray& receiver_key )
{
  if( !circle.isValid() || salt.size() != c_saltSize || !isKnownEnd( sender, sender_key ) || !isKnownEnd( receiver, receiver_key ) )
    return QByteArray();
  QMessageAuthenticationCode mac( QCryptographicHash::Sha256, circle.key().toUtf8() );
  mac.addData( QByteArrayView( c_label, static_cast<qsizetype>( sizeof( c_label ) ) ) ); // its NUL included: the label ends where the salt starts
  mac.addData( salt );
  mac.addData( sender.toRfc4122() );
  mac.addData( sender_key );
  mac.addData( receiver.toRfc4122() );
  mac.addData( receiver_key );
  return mac.result().left( c_size );
}

QList<QByteArray> CircleLinkToken::declaration( const CircleList& circles, const QByteArray& salt, const QUuid& sender, const QByteArray& sender_key,
                                                const QUuid& receiver, const QByteArray& receiver_key )
{
  if( salt.size() != c_saltSize || !isKnownEnd( sender, sender_key ) || !isKnownEnd( receiver, receiver_key ) )
    return {};

  QList<QByteArray> tokens;
  const CircleList announced = circles.announced(); // held: names() is a reference into it
  for( const CircleName& circle : announced.names() )
  {
    if( const QByteArray token = of( circle, salt, sender, sender_key, receiver, receiver_key ); !token.isEmpty() && tokens.size() < c_count )
      tokens.append( token );
  }
  // **Padding is random bytes**: a receiver tells it from no circle of its own, and the salt leaves no token to
  // compare with an earlier declaration.
  while( tokens.size() < c_count )
    tokens.append( randomBytes( c_size ) );
  std::ranges::sort( tokens ); // the order tells nothing of which are circles
  return tokens;
}

CircleList CircleLinkToken::sharedBy( const CircleList& mine, const QByteArray& salt, const QList<QByteArray>& tokens, const QUuid& sender,
                                      const QByteArray& sender_key, const QUuid& receiver, const QByteArray& receiver_key )
{
  CircleList shared;
  if( tokens.isEmpty() )
    return shared;
  const QList<QByteArray> read = tokens.first( std::min<qsizetype>( tokens.size(), c_count ) ); // never more than a declaration holds
  const CircleList counted = mine.announced();
  for( const CircleName& circle : counted.names() )
  {
    const QByteArray token = of( circle, salt, sender, sender_key, receiver, receiver_key );
    if( !token.isEmpty() && read.contains( token ) )
      (void)shared.add( circle.text() ); // one of mine: never refused
  }
  return shared;
}
