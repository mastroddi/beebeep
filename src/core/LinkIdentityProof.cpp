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


#include "LinkIdentityProof.h"

#include <QMessageAuthenticationCode>
#include <QtEndian>

#include <openssl/crypto.h>

namespace
{

constexpr int c_uuidSize = 16;

QByteArray computeTag( const QByteArray& uuid_bytes, const QByteArray& link_confirmation_key,
                       LinkIdentityProof::SenderRole sender_role, quint64 link_id )
{
  QByteArray message = uuid_bytes;
  message.append( static_cast<char>( sender_role ) );
  char link_id_bytes[ sizeof( quint64 ) ];
  qToBigEndian( link_id, link_id_bytes );
  message.append( link_id_bytes, static_cast<qsizetype>( sizeof( link_id_bytes ) ) );
  return QMessageAuthenticationCode::hash( message, link_confirmation_key, QCryptographicHash::Sha256 );
}

} // anonymous namespace

namespace LinkIdentityProof
{

QByteArray pack( const QUuid& local_uuid, const QByteArray& link_confirmation_key, SenderRole sender_role, quint64 link_id )
{
  if( link_confirmation_key.isEmpty() )
    return QByteArray();

  const QByteArray uuid_bytes = local_uuid.toRfc4122();
  return uuid_bytes + computeTag( uuid_bytes, link_confirmation_key, sender_role, link_id );
}

bool verify( const QByteArray& data, const QByteArray& link_confirmation_key, SenderRole sender_role, quint64 link_id, QUuid& out_uuid )
{
  // Trailing bytes are a later build's appended fields: ignored.
  if( data.size() < c_proofSize || link_confirmation_key.isEmpty()
      || static_cast<quint8>( sender_role ) >= static_cast<quint8>( SenderRole::NumSenderRoles ) )
    return false;

  const QByteArray uuid_bytes = data.left( c_uuidSize );
  const QUuid uuid = QUuid::fromRfc4122( uuid_bytes );
  if( uuid.isNull() )
    return false;

  const QByteArray expected_tag = computeTag( uuid_bytes, link_confirmation_key, sender_role, link_id );
  // Constant time: a tag compared byte by byte with an early exit tells a
  // forger how many leading bytes it got right.
  if( CRYPTO_memcmp( expected_tag.constData(), data.constData() + c_uuidSize, static_cast<std::size_t>( expected_tag.size() ) ) != 0 )
    return false;

  out_uuid = uuid;
  return true;
}

} // namespace LinkIdentityProof
