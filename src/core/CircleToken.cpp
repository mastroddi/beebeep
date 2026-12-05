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



#include "CircleToken.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>

namespace
{
constexpr char c_label[] = "beebeep-circle-v1";
} // anonymous namespace

QByteArray CircleToken::of( const CircleName& circle, const QByteArray& announce_id )
{
  if( !circle.isValid() || announce_id.isEmpty() )
    return QByteArray();
  QMessageAuthenticationCode mac( QCryptographicHash::Sha256, circle.key().toUtf8() );
  mac.addData( QByteArrayView( c_label, static_cast<qsizetype>( sizeof( c_label ) ) ) ); // its NUL included: the label ends where the id starts
  mac.addData( announce_id );
  return mac.result().left( c_size );
}

QList<QByteArray> CircleToken::ofAll( const CircleList& circles, const QByteArray& announce_id )
{
  QList<QByteArray> tokens;
  const CircleList announced = circles.announced(); // held: names() is a reference into it
  for( const CircleName& circle : announced.names() )
  {
    if( const QByteArray token = of( circle, announce_id ); !token.isEmpty() )
      tokens.append( token );
  }
  return tokens;
}

CircleList CircleToken::sharedBy( const CircleList& mine, const QList<QByteArray>& tokens, const QByteArray& announce_id )
{
  CircleList shared;
  if( tokens.isEmpty() )
    return shared;
  for( const CircleName& circle : mine.names() )
  {
    if( tokens.contains( of( circle, announce_id ) ) )
      (void)shared.add( circle.text() ); // one of mine: never refused
  }
  return shared;
}
