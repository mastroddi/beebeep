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


#include "CompactMessageUuid.h"
#include "CompactPairKeys.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QtEndian>

namespace
{

[[nodiscard]] QByteArray idBytes( quint32 message_id )
{
  QByteArray bytes( 4, '\0' );
  qToBigEndian( message_id, bytes.data() );
  return bytes;
}

[[nodiscard]] QUuid uuidOf( QByteArray digest )
{
  QByteArray bytes = digest.left( 16 );
  bytes[ 6 ] = static_cast<char>( ( static_cast<quint8>( bytes.at( 6 ) ) & 0x0F ) | 0x80 ); // version 8
  bytes[ 8 ] = static_cast<char>( ( static_cast<quint8>( bytes.at( 8 ) ) & 0x3F ) | 0x80 ); // RFC 9562 variant
  return QUuid::fromRfc4122( bytes );
}

[[nodiscard]] QUuid privateUuid( const CompactPairKeys& keys, const QByteArray& sender_key, const QByteArray& recipient_key, quint32 message_id )
{
  if( !keys.isValid() )
    return QUuid();
  QMessageAuthenticationCode mac( QCryptographicHash::Sha256, keys.uuidKey() );
  mac.addData( sender_key );
  mac.addData( recipient_key );
  mac.addData( idBytes( message_id ) );
  return uuidOf( mac.result() );
}

} // anonymous namespace

namespace CompactMessageUuid
{

QUuid fromLocal( const CompactPairKeys& keys, quint32 message_id )
{
  return privateUuid( keys, keys.localPublicKey(), keys.peerPublicKey(), message_id );
}

QUuid fromPeer( const CompactPairKeys& keys, quint32 message_id )
{
  return privateUuid( keys, keys.peerPublicKey(), keys.localPublicKey(), message_id );
}

} // namespace CompactMessageUuid
