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

#include "NetworkDiscoveryProtocol.h"
#include "DiscoveryDatagramKey.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** The form byte of a version-2 datagram: what follows the clear header. */
constexpr quint8 c_formOpen = 0;
constexpr quint8 c_formSealed = 1;

/** magic (8) | version (1) | form (1) -- in clear always, and the seal's additional data. */
constexpr qsizetype c_headerSize = 10;

[[nodiscard]] QByteArray header( quint8 form )
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << NetworkDiscoveryProtocol::c_magic << NetworkDiscoveryProtocol::c_protocolVersion << form;
  return bytes;
}

} // anonymous namespace

namespace NetworkDiscoveryProtocol
{

bool hasMagic( const QByteArray& datagram ) noexcept
{
  if( datagram.size() < static_cast<qsizetype>( sizeof( c_magic ) ) )
    return false;
  quint64 magic = 0;
  for( int i = 0; i < static_cast<int>( sizeof( c_magic ) ); ++i )
    magic = ( magic << 8 ) | static_cast<quint8>( datagram.at( i ) );
  return magic == c_magic;
}

QByteArray packDatagram( DiscoveryDatagramKind kind, const QByteArray& payload, const DiscoveryDatagramKey& key )
{
  QByteArray body;
  body.reserve( 1 + payload.size() );
  body.append( static_cast<char>( kind ) );
  body.append( payload );

  QByteArray datagram;
  if( !key.isValid() )
  {
    datagram = header( c_formOpen ) + body;
  }
  else
  {
    const QByteArray clear_header = header( c_formSealed );
    const QByteArray sealed = key.seal( clear_header, body );
    if( sealed.isEmpty() )
      return {};
    datagram = clear_header + sealed;
  }

  if( datagram.size() > c_maxDatagramBytes )
    return {};
  return datagram;
}

bool unpackDatagram( const QByteArray& datagram, const DiscoveryDatagramKey& key, DiscoveryDatagramKind& kind, QByteArray& payload,
                     DiscoveryDatagramRefusal* refusal )
{
  const auto refuse = [ refusal ]( DiscoveryDatagramRefusal why )
  {
    if( refusal != nullptr )
      *refusal = why;
    return false;
  };

  if( datagram.size() < c_headerSize )
    return refuse( DiscoveryDatagramRefusal::NotOurs );

  QDataStream stream( datagram );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint64 magic = 0;
  quint8 version = 0;
  quint8 form = 0;
  stream >> magic >> version >> form;
  if( stream.status() != QDataStream::Ok || magic != c_magic || version != c_protocolVersion )
    return refuse( DiscoveryDatagramRefusal::NotOurs );
  if( form != c_formOpen && form != c_formSealed )
    return refuse( DiscoveryDatagramRefusal::NotOurs );

  QByteArray body = datagram.mid( c_headerSize );
  // A sealed body holds its salt, a kind byte at least, and its tag.
  const bool has_sealed_shape = body.size() >= DiscoveryDatagramKey::c_overhead + 1;
  const bool has_known_kind = !body.isEmpty() && static_cast<quint8>( body.at( 0 ) ) < static_cast<quint8>( DiscoveryDatagramKind::NumDiscoveryDatagramKinds );

  const quint8 expected_form = key.isValid() ? c_formSealed : c_formOpen;
  if( form != expected_form )
  {
    const bool has_shape = form == c_formSealed ? has_sealed_shape : has_known_kind && body.size() > 1;
    return refuse( has_shape ? DiscoveryDatagramRefusal::OtherForm : DiscoveryDatagramRefusal::NotOurs );
  }

  if( form == c_formSealed )
  {
    if( !has_sealed_shape )
      return refuse( DiscoveryDatagramRefusal::NotOurs );
    QByteArray opened;
    if( !key.open( datagram.left( c_headerSize ), body, opened ) )
      return refuse( DiscoveryDatagramRefusal::SealNotOpened );
    body = opened;
  }

  if( body.isEmpty() )
    return refuse( DiscoveryDatagramRefusal::NotOurs );
  const quint8 read_kind = static_cast<quint8>( body.at( 0 ) );
  if( read_kind >= static_cast<quint8>( DiscoveryDatagramKind::NumDiscoveryDatagramKinds ) )
    return refuse( DiscoveryDatagramRefusal::NotOurs );

  kind = static_cast<DiscoveryDatagramKind>( read_kind );
  payload = body.mid( 1 );
  if( refusal != nullptr )
    *refusal = DiscoveryDatagramRefusal::None;
  return true;
}

} // namespace NetworkDiscoveryProtocol
