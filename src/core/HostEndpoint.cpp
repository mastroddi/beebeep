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


#include "HostEndpoint.h"
#include "WrittenAddress.h"

#include <QHostAddress>
#include <QUrl>

#include <algorithm>

namespace
{
constexpr qsizetype c_maxHostNameLength = 253;
constexpr qsizetype c_maxLabelLength = 63;

/** @brief The port written in text, or 0 when it is not a number from 1 to 65535. */
quint16 parsePort( QStringView text )
{
  bool port_ok = false;
  const uint port = text.toUInt( &port_ok );
  if( !port_ok || port == 0 || port > 65535 )
    return 0;
  return static_cast<quint16>( port );
}

/** @brief True when host is a literal IPv4/IPv6 address (with its scope, if any). */
bool isAddress( QStringView host )
{
  return !WrittenAddress::read( host ).isNull();
}
} // namespace

bool HostEndpoint::isValid() const
{
  return isAddress( host ) || isValidHostName( host );
}

bool HostEndpoint::isLiteralAddress() const
{
  return isAddress( host );
}

QString HostEndpoint::toString() const
{
  if( port == 0 )
    return host;
  if( host.contains( QLatin1Char( ':' ) ) )
    return QStringLiteral( "[%1]:%2" ).arg( host ).arg( port );
  return QStringLiteral( "%1:%2" ).arg( host ).arg( port );
}

HostEndpoint HostEndpoint::fromString( QStringView text, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  const QStringView trimmed = text.trimmed();
  if( trimmed.isEmpty() )
    return {};

  QStringView host_view;
  quint16 port = 0;
  if( trimmed.startsWith( u'[' ) )
  {
    // [IPv6] or [IPv6]:port -- the brackets only ever hold an address.
    const qsizetype close_index = trimmed.indexOf( u']' );
    if( close_index < 0 )
      return {};
    host_view = trimmed.mid( 1, close_index - 1 );
    const QStringView suffix = trimmed.mid( close_index + 1 );
    if( !suffix.isEmpty() )
    {
      if( !suffix.startsWith( u':' ) )
        return {};
      port = parsePort( suffix.mid( 1 ) );
      if( port == 0 )
        return {};
    }
    if( !host_view.contains( u':' ) || !isAddress( host_view ) )
      return {};
  }
  else if( trimmed.count( u':' ) >= 2 )
  {
    // A bare IPv6 address: no port, its colons would be read as one.
    host_view = trimmed;
    if( !isAddress( host_view ) )
      return {};
  }
  else
  {
    const qsizetype colon_index = trimmed.indexOf( u':' );
    host_view = colon_index < 0 ? trimmed : trimmed.left( colon_index );
    if( colon_index >= 0 )
    {
      port = parsePort( trimmed.mid( colon_index + 1 ) );
      if( port == 0 )
        return {};
    }
    if( !isAddress( host_view ) && !isValidHostName( host_view ) )
      return {};
  }

  HostEndpoint endpoint;
  endpoint.host = WrittenAddress::withoutLeadingZeros( host_view ); // whoever reads it again reads the same address
  endpoint.port = port;
  if( ok != nullptr )
    *ok = true;
  return endpoint;
}

bool HostEndpoint::isValidHostName( QStringView name )
{
  if( name.endsWith( u'.' ) )
    name.chop( 1 );
  if( name.isEmpty() )
    return false;

  // An international name is checked as the resolver will send it.
  const QByteArray ascii_name = QUrl::toAce( name.toString() );
  if( ascii_name.isEmpty() || ascii_name.size() > c_maxHostNameLength )
    return false;

  const QList<QByteArray> labels = ascii_name.split( '.' );
  for( const QByteArray& label : labels )
  {
    if( label.isEmpty() || label.size() > c_maxLabelLength || label.startsWith( '-' ) || label.endsWith( '-' ) )
      return false;
    for( const char c : label )
    {
      const bool allowed = ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '-' || c == '_';
      if( !allowed )
        return false;
    }
  }

  // No top-level domain is all digits: "192.168.1.300" is a mistyped
  // address, never a name to look up.
  const QByteArray& last_label = labels.constLast();
  return !std::ranges::all_of( last_label, []( char c ) { return c >= '0' && c <= '9'; } );
}
