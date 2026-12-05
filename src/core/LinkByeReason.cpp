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


#include "LinkByeReason.h"
#include "TextRules.h"

#include <QtEndian>

const char* linkByeReasonName( LinkByeReason reason ) noexcept
{
  switch( reason )
  {
  case LinkByeReason::Unspecified:                   return "Unspecified";
  case LinkByeReason::HelloMalformed:                return "HelloMalformed";
  case LinkByeReason::HandshakeExpected:             return "HandshakeExpected";
  case LinkByeReason::NetworkPasswordMismatch:       return "NetworkPasswordMismatch";
  case LinkByeReason::NoIdentityKey:                 return "NoIdentityKey";
  case LinkByeReason::InvalidLinkId:                 return "InvalidLinkId";
  case LinkByeReason::EncryptionPolicyIncompatible:  return "EncryptionPolicyIncompatible";
  case LinkByeReason::CompressionPolicyIncompatible: return "CompressionPolicyIncompatible";
  case LinkByeReason::KeyExchangeFailed:             return "KeyExchangeFailed";
  case LinkByeReason::AuthenticationFailed:          return "AuthenticationFailed";
  case LinkByeReason::IdentityNotProven:             return "IdentityNotProven";
  case LinkByeReason::TooManyBeforeIdentity:         return "TooManyBeforeIdentity";
  case LinkByeReason::IdentityTimeout:               return "IdentityTimeout";
  case LinkByeReason::KeepaliveTimeout:              return "KeepaliveTimeout";
  case LinkByeReason::DuplicateLink:                 return "DuplicateLink";
  case LinkByeReason::LinkClosed:                    return "LinkClosed";
  case LinkByeReason::OutOfSight:                    return "OutOfSight";
  case LinkByeReason::SightNotDeclared:              return "SightNotDeclared";
  case LinkByeReason::HelloSealNewer:                return "HelloSealNewer";
  case LinkByeReason::ConnectionIdle:                return "ConnectionIdle";
  case LinkByeReason::IdentityInUse:                 return "IdentityInUse";
  case LinkByeReason::TooMuchBeforeIdentity:         return "TooMuchBeforeIdentity";
  case LinkByeReason::LinkLimitReached:              return "LinkLimitReached";
  case LinkByeReason::NotAnswered:                   return "NotAnswered";
  case LinkByeReason::NumLinkByeReasons:             break;
  }
  return "Unknown";
}

namespace
{

constexpr qsizetype c_codeBytes = 1;
constexpr qsizetype c_textLengthBytes = 2;

} // anonymous namespace

QByteArray packLinkBye( LinkByeReason reason, const QString& text )
{
  const QByteArray text_bytes = TextRules::cleanSingleLine( text, c_maxLinkByeTextLength ).toUtf8();
  QByteArray data( c_codeBytes + c_textLengthBytes, '\0' );
  data[ 0 ] = static_cast<char>( reason );
  qToBigEndian<quint16>( static_cast<quint16>( text_bytes.size() ), data.data() + c_codeBytes );
  data.append( text_bytes );
  return data;
}

LinkByeReason unpackLinkBye( const QByteArray& data, QString* text )
{
  if( text != nullptr )
    text->clear();
  if( data.isEmpty() )
    return LinkByeReason::Unspecified;

  const quint8 value = static_cast<quint8>( data.at( 0 ) );
  const LinkByeReason reason = value < static_cast<quint8>( LinkByeReason::NumLinkByeReasons ) ? static_cast<LinkByeReason>( value ) : LinkByeReason::Unspecified;
  if( text == nullptr || data.size() < c_codeBytes + c_textLengthBytes )
    return reason;

  const qsizetype text_length = qFromBigEndian<quint16>( data.constData() + c_codeBytes );
  if( data.size() - c_codeBytes - c_textLengthBytes < text_length )
    return reason; // cut short: the code still counts
  *text = TextRules::cleanSingleLine( QString::fromUtf8( data.mid( c_codeBytes + c_textLengthBytes, text_length ) ), c_maxLinkByeTextLength );
  return reason;
}
