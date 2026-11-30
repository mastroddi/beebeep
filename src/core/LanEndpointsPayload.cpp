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
#include "LanEndpointsPayload.h"
#include "WireString.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** @brief Whether an entry read can be dialed: a parsed address, a prefix its family allows, a port. */
bool isDialable( const LanEndpoint& endpoint )
{
  if( endpoint.address.isNull() || endpoint.port == 0 || endpoint.prefixLength < 0 )
    return false;
  const int longest_prefix = endpoint.address.protocol() == QAbstractSocket::IPv4Protocol ? 32 : 128;
  return endpoint.prefixLength <= longest_prefix;
}
} // anonymous namespace

LanEndpointsPayload::LanEndpointsPayload( const QList<LanEndpoint>& endpoints )
 : m_endpoints( endpoints )
{
}

QByteArray LanEndpointsPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qsizetype count = std::min<qsizetype>( m_endpoints.size(), c_maxEndpoints );
  stream << c_formatVersion << static_cast<quint16>( count );
  for( qsizetype i = 0; i < count; ++i )
  {
    const LanEndpoint& endpoint = m_endpoints.at( i );
    QHostAddress address = endpoint.address;
    address.setScopeId( QString() ); // a scope names an interface of the writer's, nothing the reader can use
    WireString::writeAddress( stream, address );
    stream << static_cast<quint8>( std::clamp( endpoint.prefixLength, 0, 255 ) ) << endpoint.port;
    WireString::writeId( stream, endpoint.networkId );
  }
  return bytes;
}

LanEndpointsPayload LanEndpointsPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint16 count = 0;
  stream >> version >> count;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion || count > c_maxEndpoints )
    return LanEndpointsPayload();

  QList<LanEndpoint> endpoints;
  endpoints.reserve( count );
  for( quint16 i = 0; i < count; ++i )
  {
    quint8 prefix_length = 0;
    LanEndpoint endpoint;
    endpoint.address = WireString::readAddress( stream );
    stream >> prefix_length >> endpoint.port;
    endpoint.networkId = WireString::readId( stream );
    if( stream.status() != QDataStream::Ok )
      return LanEndpointsPayload();
    endpoint.prefixLength = prefix_length;
    if( isDialable( endpoint ) )
      endpoints.append( endpoint );
  }

  if( ok != nullptr )
    *ok = true;
  return LanEndpointsPayload( endpoints );
}
