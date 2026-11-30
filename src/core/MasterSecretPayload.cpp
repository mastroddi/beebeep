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

#include "MasterSecretPayload.h"
#include "KeychainMasterSecret.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{

constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_flagIdentity = 0x01;

} // anonymous namespace

bool MasterSecretPayload::hasIdentity() const noexcept
{
  return !identityUuid.isNull() && !e2ePrivateKey.isEmpty() && !e2ePublicKey.isEmpty();
}

QByteArray MasterSecretPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  const bool identity = hasIdentity();
  const quint8 flags = static_cast<quint8>( ( identity ? c_flagIdentity : 0 ) | ( laterFlags & ~c_flagIdentity ) );
  stream << std::max( formatVersion, c_formatVersion ) << master << flags;
  if( identity )
    stream << identityUuid.toRfc4122() << e2ePrivateKey << e2ePublicKey;
  stream.writeRawData( trailingBytes.constData(), static_cast<int>( trailingBytes.size() ) );
  return bytes;
}

MasterSecretPayload MasterSecretPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  MasterSecretPayload payload;
  if( bytes.size() == KeychainMasterSecret::c_size )
  {
    payload.master = bytes; // the plain form: a master, no identity
    if( ok != nullptr )
      *ok = true;
    return payload;
  }

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  quint8 version = 0;
  quint8 flags = 0;
  QByteArray master;
  stream >> version >> master >> flags;
  if( stream.status() != QDataStream::Ok || version < 1 )
    return MasterSecretPayload();
  QUuid identity_uuid;
  QByteArray private_key;
  QByteArray public_key;
  if( flags & c_flagIdentity )
  {
    QByteArray uuid_bytes;
    stream >> uuid_bytes >> private_key >> public_key;
    if( stream.status() != QDataStream::Ok )
      return MasterSecretPayload();
    identity_uuid = QUuid::fromRfc4122( uuid_bytes );
  }
  payload.master = master;
  payload.identityUuid = identity_uuid;
  payload.e2ePrivateKey = private_key;
  payload.e2ePublicKey = public_key;
  payload.formatVersion = version;
  payload.laterFlags = static_cast<quint8>( flags & ~c_flagIdentity );
  payload.trailingBytes = bytes.mid( stream.device()->pos() );
  if( ok != nullptr )
    *ok = true;
  return payload;
}
