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

#include "NetworkAddress.h"
#include "WrittenAddress.h"


NetworkAddress::NetworkAddress()
 : m_hostAddress(), m_hostPort( 0 )
{
}

NetworkAddress::NetworkAddress( const NetworkAddress& na )
{
  (void)operator=( na );
}

NetworkAddress::NetworkAddress( const QHostAddress& ha, quint16 hp )
 : m_hostAddress( normalizedHostAddress( ha ) ), m_hostPort( hp )
{
}

NetworkAddress::NetworkAddress( const QString& ha, quint16 hp )
 : m_hostAddress( normalizedHostAddress( WrittenAddress::read( ha ) ) ), m_hostPort( hp )
{
}

QHostAddress NetworkAddress::normalizedHostAddress( const QHostAddress& address )
{
  if( address.protocol() != QAbstractSocket::IPv6Protocol )
    return address;

  // Checked by hand rather than through toIPv4Address(), whose own rules
  // also fold other shapes of IPv6 address.
  const Q_IPV6ADDR bytes = address.toIPv6Address();
  for( int i = 0; i < 10; ++i )
  {
    if( bytes[ i ] != 0 )
      return address;
  }
  if( bytes[ 10 ] != 0xff || bytes[ 11 ] != 0xff )
    return address;

  return QHostAddress( ( quint32( bytes[ 12 ] ) << 24 ) | ( quint32( bytes[ 13 ] ) << 16 ) | ( quint32( bytes[ 14 ] ) << 8 ) | quint32( bytes[ 15 ] ) );
}

NetworkAddress& NetworkAddress::operator=( const NetworkAddress& na )
{
  if( this != &na )
  {
    m_hostAddress = na.m_hostAddress;
    m_hostPort = na.m_hostPort;
  }
  return *this;
}

bool NetworkAddress::isAssignableLinkLocal() const
{
  // Returns false immediately if the address is not even Link-Local
  if( !isLinkLocal() )
    return false;

  // RFC 3927 reserved range checks apply only to IPv4
  if( isIPv4Address() )
  {
    // Exclude the first 256 addresses (169.254.0.0/24) and the last 256 addresses (169.254.255.0/24)
    static const QPair<QHostAddress, int> reservedFirst = QHostAddress::parseSubnet("169.254.0.0/24");
    static const QPair<QHostAddress, int> reservedLast  = QHostAddress::parseSubnet("169.254.255.0/24");

    if (m_hostAddress.isInSubnet(reservedFirst) || m_hostAddress.isInSubnet(reservedLast))
    {
      return false;
    }
  }

  return true;
}

QString NetworkAddress::toString() const
{
  if( !isHostAddressValid() )
    return QString();
  else if( isIPv6Address() && m_hostPort > 0 )
    return QString( "[%1]:%2" ).arg( m_hostAddress.toString() ).arg( m_hostPort );
  else if( m_hostPort > 0 )
    return QString( "%1:%2" ).arg( m_hostAddress.toString() ).arg( m_hostPort );
  else
    return m_hostAddress.toString();
}

bool NetworkAddress::fromString( const QString& address_string )
{
  setHostAddress( QHostAddress() );
  setHostPort( 0 );

  const QStringView str_view = QStringView( address_string ).trimmed();

  if( str_view.isEmpty() )
    return false;

  QStringView host_address_view;
  int parsed_port = 0;
  bool port_specified = false;

  // IPv6 address enclosed in square brackets: [2001:db8::1]:6475 or [2001:db8::1]
  if( str_view.startsWith( u'[' ) )
  {
    const int close_bracket_index = str_view.lastIndexOf( u']' );
    if( close_bracket_index == -1 )
      return false;

    host_address_view = str_view.mid( 1, close_bracket_index - 1 );

    const QStringView suffix = str_view.mid( close_bracket_index + 1 );
    if( !suffix.isEmpty() )
    {
      if( !suffix.startsWith( u':' ) )
        return false;

      bool port_ok = false;
      parsed_port = suffix.mid( 1 ).toInt( &port_ok );
      if( !port_ok )
        return false;

      port_specified = true;
    }
  }
  // IPv4 with port (192.168.1.1:8080) or raw IPv6 without brackets (::1 or 2001:db8::1)
  else
  {
    const int last_colon = str_view.lastIndexOf( u':' );
    const int first_colon = str_view.indexOf( u':' );

    if( last_colon != -1 && last_colon == first_colon && last_colon > 0 )
    {
      bool port_ok = false;
      parsed_port = str_view.mid( last_colon + 1 ).toInt( &port_ok );

      if( port_ok )
      {
        host_address_view = str_view.left( last_colon );
        port_specified = true;
      }
      else
        host_address_view = str_view;
    }
    else
      host_address_view = str_view;
  }

  const QHostAddress host_address = WrittenAddress::read( host_address_view );
  if( host_address.isNull() )
    return false;

  if( port_specified )
  {
    if( parsed_port < 1 || parsed_port > 65535 )
      return false;

    setHostPort( static_cast<quint16>( parsed_port ) );
  }

  setHostAddress( host_address );
  return true;
}
