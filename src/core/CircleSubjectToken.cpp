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

#include "CircleSubjectToken.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>

#include <algorithm>

namespace
{
/** Its own label: a subject's token is never a link's, whatever the bytes after it. */
constexpr char c_label[] = "beebeep-circle-subject-1";
} // anonymous namespace

QByteArray CircleSubjectToken::of( const CircleName& circle, const QUuid& subject, const QByteArray& subject_key )
{
  if( !circle.isValid() || subject.isNull() || subject_key.isEmpty() )
    return QByteArray();
  QMessageAuthenticationCode mac( QCryptographicHash::Sha256, circle.key().toUtf8() );
  mac.addData( QByteArrayView( c_label, static_cast<qsizetype>( sizeof( c_label ) ) ) ); // its NUL included: the label ends where the subject starts
  mac.addData( subject.toRfc4122() );
  mac.addData( subject_key );
  return mac.result().left( c_size );
}

QList<QByteArray> CircleSubjectToken::listOf( const CircleList& circles, const QUuid& subject, const QByteArray& subject_key )
{
  QList<QByteArray> tokens;
  const CircleList announced = circles.announced(); // held: names() is a reference into it
  for( const CircleName& circle : announced.names() )
  {
    if( const QByteArray token = of( circle, subject, subject_key ); !token.isEmpty() && tokens.size() < c_maxCount )
      tokens.append( token );
  }
  std::ranges::sort( tokens ); // the order tells nothing of which circle came first
  return tokens;
}

CircleList CircleSubjectToken::sharedBy( const CircleList& mine, const QList<QByteArray>& tokens, const QUuid& subject, const QByteArray& subject_key )
{
  CircleList shared;
  if( tokens.isEmpty() )
    return shared;
  const QList<QByteArray> read = tokens.first( std::min<qsizetype>( tokens.size(), c_maxCount ) ); // never more than a list holds
  const CircleList counted = mine.announced();
  for( const CircleName& circle : counted.names() )
  {
    const QByteArray token = of( circle, subject, subject_key );
    if( !token.isEmpty() && read.contains( token ) )
      (void)shared.add( circle.text() ); // one of mine: never refused
  }
  return shared;
}

void CircleSubjectToken::writeTo( QDataStream& stream, const QList<QByteArray>& tokens )
{
  QList<QByteArray> written;
  for( const QByteArray& token : tokens )
  {
    if( token.size() == c_size && written.size() < c_maxCount )
      written.append( token );
  }
  stream << static_cast<quint8>( written.size() );
  for( const QByteArray& token : std::as_const( written ) )
    stream.writeRawData( token.constData(), c_size );
}

QList<QByteArray> CircleSubjectToken::readFrom( QDataStream& stream )
{
  quint8 count = 0;
  stream >> count;
  QList<QByteArray> tokens;
  for( int index = 0; index < count && stream.status() == QDataStream::Ok; ++index )
  {
    QByteArray token( c_size, Qt::Uninitialized );
    if( stream.readRawData( token.data(), c_size ) != c_size )
    {
      stream.setStatus( QDataStream::ReadPastEnd );
      break;
    }
    if( tokens.size() < c_maxCount )
      tokens.append( token );
  }
  return stream.status() == QDataStream::Ok ? tokens : QList<QByteArray>();
}
