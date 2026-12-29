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


#include "HostToContact.h"
#include "NetworkDefaults.h"
#include "WrittenAddress.h"

#include <QHostAddress>
#include <QStringList>

namespace
{
/** @brief The widest prefix that still holds an address besides its network and broadcast ones: a /30. */
constexpr int c_maxSubnetPrefixLength = 30;
/** @brief The legacy spelling's prefix: `a.b.c.255` is the /24 it ends. */
constexpr int c_legacySubnetPrefixLength = 24;

/** @brief The address part of host, without a trailing `:port` when host is an IPv4 form. */
QString withoutIPv4Port( const QString& host )
{
  const qsizetype colon = host.lastIndexOf( QLatin1Char( ':' ) );
  return colon > 0 && host.count( QLatin1Char( ':' ) ) == 1 ? host.left( colon ) : host;
}

/** @brief True for a line that names a whole subnet: `10.0.5.0/24`, or the legacy `10.0.5.255` (a port after either too, to be refused). */
bool namesSubnet( const QString& host )
{
  if( host.contains( QLatin1Char( '/' ) ) )
    return true;
  const QHostAddress address = WrittenAddress::read( withoutIPv4Port( host ) );
  return address.protocol() == QAbstractSocket::IPv4Protocol && ( address.toIPv4Address() & 0xFF ) == 0xFF;
}

/**
 * @brief Reads a subnet line's first word into host (Way::Subnet), or says why not.
 * @return An empty string when host is filled in; otherwise the reason, for the warning.
 */
QString parseSubnet( const QString& given_text, HostToContact& host )
{
  // 5.x wrote its own lines as `a.b.c.255:36475` (an import copies them): the discovery port named is no other port.
  QString text = given_text;
  if( !text.contains( QLatin1Char( '/' ) ) && withoutIPv4Port( text ) != text
      && text.section( QLatin1Char( ':' ), 1 ) == QString::number( NetworkDefaults::c_broadcastPort ) )
    text = withoutIPv4Port( text );
  if( text.contains( QLatin1Char( ']' ) ) || ( text.contains( QLatin1Char( '/' ) ) && text.section( QLatin1Char( '/' ), 1 ).contains( QLatin1Char( ':' ) ) )
      || ( !text.contains( QLatin1Char( '/' ) ) && withoutIPv4Port( text ) != text ) )
    return QStringLiteral( "gives a port other than %1, but a subnet line is always announced to on the discovery port" ).arg( NetworkDefaults::c_broadcastPort );

  QHostAddress address;
  int prefix_length = c_legacySubnetPrefixLength;
  if( const qsizetype slash = text.indexOf( QLatin1Char( '/' ) ); slash >= 0 )
  {
    const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet( WrittenAddress::withoutLeadingZeros( QStringView( text ).left( slash ) ) + text.mid( slash ) );
    address = subnet.first;
    prefix_length = subnet.second;
  }
  else
  {
    address = WrittenAddress::read( text );
  }
  if( address.isNull() )
    return QStringLiteral( "is not a subnet (a.b.c.d/n, or a.b.c.255 for a /24)" );
  if( address.protocol() != QAbstractSocket::IPv4Protocol )
    return QStringLiteral( "names an IPv6 subnet, which is never announced to address by address" );
  if( prefix_length > c_maxSubnetPrefixLength )
    return QStringLiteral( "names a /31 or a /32, which holds no address to announce to -- write the host itself" );

  const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
  host.way = HostToContact::Way::Subnet;
  host.endpoint.host = QHostAddress( address.toIPv4Address() & mask ).toString();
  host.endpoint.port = 0;
  host.prefixLength = prefix_length;
  return QString();
}

/** @brief True for an IPv4 host given with a port that is not the discovery one: with `tcp`, a computer even at .255. */
bool namesComputerPort( const QString& host )
{
  return !host.contains( QLatin1Char( '/' ) ) && withoutIPv4Port( host ) != host
      && host.section( QLatin1Char( ':' ), 1 ) != QString::number( NetworkDefaults::c_broadcastPort );
}
} // namespace

HostToContact HostToContact::fromLine( const QString& line, QString* refusal )
{
  HostToContact host;
  refusal->clear();
  const QStringList words = line.simplified().split( QLatin1Char( ' ' ) );
  if( words.size() > 2 )
  {
    *refusal = QStringLiteral( "says more than \"host[:port] [udp|tcp]\"" );
    return host;
  }
  if( words.size() == 2 )
  {
    const QString way = words.at( 1 ).toLower();
    if( way == QLatin1String( "tcp" ) )
    {
      host.way = Way::Dial;
    }
    else if( way != QLatin1String( "udp" ) )
    {
      *refusal = QStringLiteral( "ends with \"%1\", but the way is udp or tcp" ).arg( words.at( 1 ) );
      return host;
    }
  }

  const QString& name = words.at( 0 );
  if( namesSubnet( name ) && !( host.way == Way::Dial && namesComputerPort( name ) ) )
  {
    if( host.way == Way::Dial )
      *refusal = QStringLiteral( "names a subnet with tcp, but a subnet is only ever announced to, never dialed" );
    else
      *refusal = parseSubnet( name, host );
    return host;
  }

  bool parsed = false;
  host.endpoint = HostEndpoint::fromString( name, &parsed );
  if( !parsed )
    *refusal = QStringLiteral( "is neither an address nor a host name" );
  return host;
}

QString HostToContact::toLine() const
{
  switch( way )
  {
    case Way::Subnet:
      return QStringLiteral( "%1/%2" ).arg( endpoint.host ).arg( prefixLength );
    case Way::Dial:
    {
      HostEndpoint written = endpoint;
      if( written.port == 0 && namesSubnet( written.host ) )
        written.port = NetworkDefaults::c_listenerPort; // without it the line would name the /24
      return written.toString() + QStringLiteral( " tcp" );
    }
    case Way::Announce:
      break;
  }
  return endpoint.toString();
}

bool HostToContact::isSameAs( const HostToContact& other ) const
{
  return way == other.way && endpoint.port == other.endpoint.port && prefixLength == other.prefixLength
      && endpoint.host.compare( other.endpoint.host, Qt::CaseInsensitive ) == 0;
}

int HostToContact::networks() const noexcept
{
  if( way != Way::Subnet )
    return 0;
  return prefixLength >= c_legacySubnetPrefixLength ? 1 : 1 << ( c_legacySubnetPrefixLength - prefixLength );
}
