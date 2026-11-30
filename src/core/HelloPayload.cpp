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

#include "HelloPayload.h"
#include "ProcessRunId.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

constexpr quint8 c_helloFlagWantEncryption = 0x01;
constexpr quint8 c_helloFlagRequireEncryption = 0x02;
constexpr quint8 c_helloFlagWantCompression = 0x04;
constexpr quint8 c_helloFlagRequireCompression = 0x08;
constexpr quint8 c_helloFlagOpensHandshake = 0x10;

} // anonymous namespace

HelloIntent localIntent( EncryptionPolicy encryption_policy, CompressionPolicy compression_policy, quint16 listen_port )
{
  HelloIntent intent;
  intent.wantEncryption = encryption_policy != EncryptionPolicy::Forbidden;
  intent.requireEncryption = encryption_policy == EncryptionPolicy::Required;
  intent.wantCompression = compression_policy != CompressionPolicy::Forbidden;
  intent.requireCompression = compression_policy == CompressionPolicy::Required;
  intent.listenPort = listen_port;
  return intent;
}

QByteArray packHello( const HelloIntent& intent, const QByteArray& public_key, const QByteArray& static_public_key )
{
  QByteArray payload;
  QDataStream stream( &payload, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 flags = 0;
  if( intent.wantEncryption )
    flags |= c_helloFlagWantEncryption;
  if( intent.requireEncryption )
    flags |= c_helloFlagRequireEncryption;
  if( intent.wantCompression )
    flags |= c_helloFlagWantCompression;
  if( intent.requireCompression )
    flags |= c_helloFlagRequireCompression;
  if( intent.opensHandshake )
    flags |= c_helloFlagOpensHandshake;

  stream << flags << public_key << intent.listenPort << intent.linkId << static_public_key << intent.runId;
  return payload;
}

bool unpackHello( const QByteArray& payload, HelloIntent& intent, QByteArray& public_key, QByteArray& static_public_key )
{
  QDataStream stream( payload );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 flags = 0;
  quint16 listen_port = 0;
  quint64 link_id = 0;
  stream >> flags >> public_key >> listen_port >> link_id >> static_public_key;
  QByteArray run_id;
  if( stream.status() == QDataStream::Ok && !stream.atEnd() )
    stream >> run_id; // appended after the static key: absent from a build before it

  if( stream.status() != QDataStream::Ok )
    return false;

  intent.wantEncryption = ( flags & c_helloFlagWantEncryption ) != 0;
  intent.requireEncryption = ( flags & c_helloFlagRequireEncryption ) != 0;
  intent.wantCompression = ( flags & c_helloFlagWantCompression ) != 0;
  intent.requireCompression = ( flags & c_helloFlagRequireCompression ) != 0;
  intent.opensHandshake = ( flags & c_helloFlagOpensHandshake ) != 0;
  intent.listenPort = listen_port;
  intent.linkId = link_id;
  intent.runId = run_id.size() == ProcessRunId::c_size ? run_id : QByteArray();
  return true;
}

bool negotiatePolicyAxis( bool local_forbidden, bool local_required,
                          bool peer_wants, bool peer_requires,
                          bool& effective_value )
{
  if( local_required && !peer_wants )
    return false;

  if( local_forbidden && peer_requires )
    return false;

  effective_value = !local_forbidden && peer_wants;
  return true;
}
