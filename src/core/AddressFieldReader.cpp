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


#include "AddressFieldReader.h"
#include "NetworkDefaults.h"
#include "SmartUnicastAnnounce.h"
#include "WrittenAddress.h"

#include <QHostAddress>

namespace
{
/** @brief The network an address alone stands for: its /24. */
constexpr int c_networkOfAnAddressPrefixLength = 24;
/** @brief The widest prefix that still holds two computers: a /30. */
constexpr int c_maxNetworkPrefixLength = 30;

AddressFieldReader::Reading refused( AddressFieldReader::Refusal refusal )
{
  AddressFieldReader::Reading reading;
  reading.refusal = refusal;
  return reading;
}
} // namespace

bool AddressFieldReader::isOnlyNetwork( const QString& text )
{
  const QString written = text.trimmed();
  if( written.contains( QLatin1Char( '/' ) ) )
    return true;
  bool parsed = false;
  const HostEndpoint endpoint = HostEndpoint::fromString( written, &parsed );
  if( !parsed || ( endpoint.port != 0 && endpoint.port != NetworkDefaults::c_broadcastPort ) )
    return false;
  const QHostAddress address( endpoint.host );
  if( address.protocol() != QAbstractSocket::IPv4Protocol )
    return false;
  const quint32 last = address.toIPv4Address() & 0xFF;
  return last == 0 || last == 0xFF;
}

AddressFieldReader::Reading AddressFieldReader::readUser( const QString& text )
{
  Reading reading;
  bool parsed = false;
  reading.host.way = HostToContact::Way::Dial;
  reading.host.endpoint = HostEndpoint::fromString( text, &parsed );
  if( !parsed )
    reading.refusal = Refusal::NotAnAddressOrName;
  return reading;
}

AddressFieldReader::Reading AddressFieldReader::readNetwork( const QString& text, int max_networks )
{
  const QString written = text.trimmed();
  QHostAddress address;
  int prefix_length = c_networkOfAnAddressPrefixLength;
  if( const qsizetype slash = written.indexOf( QLatin1Char( '/' ) ); slash >= 0 )
  {
    address = WrittenAddress::read( QStringView( written ).left( slash ) );
    if( address.protocol() == QAbstractSocket::IPv6Protocol )
      return refused( Refusal::IPv6Network );
    bool is_number = false;
    prefix_length = written.mid( slash + 1 ).toInt( &is_number );
    if( address.isNull() || !is_number || prefix_length < 0 || prefix_length > 32 )
      return refused( Refusal::NotANetwork );
  }
  else
  {
    bool parsed = false;
    const HostEndpoint endpoint = HostEndpoint::fromString( written, &parsed );
    if( !parsed )
      return refused( Refusal::NotANetwork );
    if( !endpoint.isLiteralAddress() )
      return refused( Refusal::NameNotNetwork );
    address = QHostAddress( endpoint.host );
    if( address.protocol() != QAbstractSocket::IPv4Protocol )
      return refused( Refusal::IPv6Network );
  }

  if( prefix_length > c_maxNetworkPrefixLength )
    return refused( Refusal::OneComputer );
  if( !SmartUnicastAnnounce::isPrivateSubnet( address, prefix_length ) )
    return refused( Refusal::PublicNetwork );

  Reading reading;
  reading.host.way = HostToContact::Way::Subnet;
  reading.host.prefixLength = prefix_length;
  const quint32 mask = ~0u << ( 32 - prefix_length ); // never 0: no private range is that wide
  reading.host.endpoint.host = QHostAddress( address.toIPv4Address() & mask ).toString();
  if( reading.host.networks() > max_networks )
    return refused( Refusal::TooLarge );
  return reading;
}

QString AddressFieldReader::refusalName( Refusal refusal )
{
  switch( refusal )
  {
    case Refusal::None:               return QStringLiteral( "none" );
    case Refusal::NotAnAddressOrName: return QStringLiteral( "notAnAddressOrName" );
    case Refusal::NameNotNetwork:     return QStringLiteral( "nameNotNetwork" );
    case Refusal::NotANetwork:        return QStringLiteral( "notANetwork" );
    case Refusal::IPv6Network:        return QStringLiteral( "ipv6Network" );
    case Refusal::OneComputer:        return QStringLiteral( "oneComputer" );
    case Refusal::PublicNetwork:      return QStringLiteral( "publicNetwork" );
    case Refusal::TooLarge:           return QStringLiteral( "tooLarge" );
    case Refusal::ThisDevice:         return QStringLiteral( "thisDevice" );
    case Refusal::Blocked:            return QStringLiteral( "blocked" );
    case Refusal::NotListed:          return QStringLiteral( "notListed" );
    case Refusal::UsersFull:          return QStringLiteral( "usersFull" );
    case Refusal::NetworksFull:       return QStringLiteral( "networksFull" );
    case Refusal::NetworkSearchOff:   return QStringLiteral( "networkSearchOff" );
    case Refusal::NotAllowed:         return QStringLiteral( "notAllowed" );
  }
  return QString();
}
