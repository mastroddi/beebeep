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

#include "ChatMessagePublicSender.h"

#include <QCryptographicHash>

#include <algorithm>

QString ChatMessagePublicSender::shortFingerprint() const
{
  if( !isValid() )
    return QString();
  const QByteArray hex = QCryptographicHash::hash( key, QCryptographicHash::Sha256 ).left( 4 ).toHex().toUpper();
  return QString::fromLatin1( hex.left( 4 ) ) + QLatin1Char( ' ' ) + QString::fromLatin1( hex.mid( 4 ) );
}

QString ChatMessagePublicSender::kindName( Kind kind )
{
  switch( kind )
  {
  case Kind::Person:
    return QStringLiteral( "person" );
  case Kind::Venue:
    return QStringLiteral( "venue" );
  case Kind::NumKinds:
    break;
  }
  return QStringLiteral( "person" );
}

std::optional<ChatMessagePublicSender::Kind> ChatMessagePublicSender::kindFromName( const QString& name )
{
  for( quint8 value = 0; value < static_cast<quint8>( Kind::NumKinds ); ++value )
  {
    if( name == kindName( static_cast<Kind>( value ) ) )
      return static_cast<Kind>( value );
  }
  return std::nullopt;
}

QJsonObject ChatMessagePublicSender::toJsonObject() const
{
  QJsonObject json;
  json["kind"] = kindName( kind );
  json["name"] = name;
  json["key"] = QString::fromLatin1( key.toBase64() );
  if( kind == Kind::Venue )
  {
    json["serial"] = static_cast<qint64>( authorisationSerial );
    json["expiryAtSecs"] = static_cast<qint64>( authorisationExpiryAtSecs );
    if( authorisationTimeUnchecked )
      json["timeUnchecked"] = true;
  }
  return json;
}

ChatMessagePublicSender ChatMessagePublicSender::fromJsonObject( const QJsonObject& json )
{
  ChatMessagePublicSender sender;
  sender.kind = kindFromName( json["kind"].toString() ).value_or( Kind::Person );
  sender.name = json["name"].toString();
  const QByteArray::FromBase64Result key = QByteArray::fromBase64Encoding( json["key"].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors );
  if( key && key.decoded.size() == c_keySize )
    sender.key = key.decoded;
  if( sender.kind == Kind::Venue )
  {
    sender.authorisationSerial = static_cast<quint32>( std::clamp<qint64>( json["serial"].toInteger(), 0, 0xffffffff ) );
    sender.authorisationExpiryAtSecs = static_cast<quint32>( std::clamp<qint64>( json["expiryAtSecs"].toInteger(), 0, 0xffffffff ) );
    sender.authorisationTimeUnchecked = json["timeUnchecked"].toBool();
  }
  return sender;
}
