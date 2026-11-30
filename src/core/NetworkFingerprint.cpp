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

#include "NetworkFingerprint.h"
#include "NetworkInterfaceFilter.h"

#include <QHostAddress>
#include <QStringList>

namespace
{

const QLatin1String c_gatewayPrefix( "gateway:" );
const QLatin1String c_systemPrefix( "system:" );
const QLatin1String c_wifiPrefix( "ssid:" );
const QLatin1String c_subnetPrefix( "subnet:" );

/** Masks address down to its first prefix_length bits -- the subnet's own network address. */
QHostAddress networkAddress( const QHostAddress& address, int prefix_length )
{
  if( address.protocol() == QAbstractSocket::IPv4Protocol )
  {
    const int bits = prefix_length < 0 || prefix_length > 32 ? 32 : prefix_length;
    const quint32 mask = bits == 0 ? 0 : 0xFFFFFFFFu << ( 32 - bits );
    return QHostAddress( address.toIPv4Address() & mask );
  }

  Q_IPV6ADDR bytes = address.toIPv6Address();
  const int bits = prefix_length < 0 || prefix_length > 128 ? 128 : prefix_length;
  for( int i = 0; i < 16; ++i )
  {
    const int byte_bits = qBound( 0, bits - i * 8, 8 );
    bytes[ i ] &= static_cast<quint8>( byte_bits == 0 ? 0 : 0xFF << ( 8 - byte_bits ) );
  }
  return QHostAddress( bytes );
}

}

namespace NetworkFingerprint
{

bool isUsableInterface( const QNetworkInterface& network_interface )
{
  return NetworkInterfaceFilter::isPeerInterface( network_interface ) && !network_interface.addressEntries().isEmpty();
}

QString interfaceKindName( const QNetworkInterface& network_interface )
{
  switch( network_interface.type() )
  {
  case QNetworkInterface::Wifi:
    return QStringLiteral( "Wi-Fi" );
  case QNetworkInterface::Ethernet:
    return QStringLiteral( "Ethernet" );
  default:
    return network_interface.humanReadableName().isEmpty() ? network_interface.name() : network_interface.humanReadableName();
  }
}

QString normalizedHardwareAddress( const QString& hardware_address )
{
  QString normalized = hardware_address.trimmed().toLower();
  normalized.replace( QLatin1Char( '-' ), QLatin1Char( ':' ) );
  QStringList octets = normalized.split( QLatin1Char( ':' ) );
  for( QString& octet : octets )
  {
    if( octet.size() == 1 )
      octet.prepend( QLatin1Char( '0' ) );
  }
  return octets.join( QLatin1Char( ':' ) );
}

QString fromGatewayHardwareAddress( const QString& hardware_address )
{
  const QString normalized = normalizedHardwareAddress( hardware_address );
  QString digits = normalized;
  digits.remove( QLatin1Char( ':' ) );
  if( digits.isEmpty() || digits.count( QLatin1Char( '0' ) ) == digits.size() )
    return QString();

  return c_gatewayPrefix + normalized;
}

QString fromWifi( const QString& gateway, const QString& subnet, const QString& ssid )
{
  if( gateway.isEmpty() || subnet.isEmpty() || ssid.isEmpty() )
    return QString();

  return c_wifiPrefix + gateway + QLatin1Char( '|' ) + subnet + QLatin1Char( '|' ) + ssid;
}

QString fromSystemNetworkId( const QUuid& system_network_id )
{
  if( system_network_id.isNull() )
    return QString();

  return c_systemPrefix + system_network_id.toString( QUuid::WithoutBraces );
}

QString subnetText( const QNetworkAddressEntry& entry )
{
  if( entry.ip().isNull() )
    return QString();

  QHostAddress address = entry.ip();
  address.setScopeId( QString() );
  const int prefix_length = entry.prefixLength();
  const int shown_prefix = prefix_length >= 0 ? prefix_length : ( address.protocol() == QAbstractSocket::IPv4Protocol ? 32 : 128 );
  return networkAddress( address, prefix_length ).toString() + QLatin1Char( '/' ) + QString::number( shown_prefix );
}

QNetworkAddressEntry preferredEntry( const QNetworkInterface& network_interface )
{
  return preferredEntry( network_interface.addressEntries() );
}

QNetworkAddressEntry preferredEntry( const QList<QNetworkAddressEntry>& entries )
{
  for( const QNetworkAddressEntry& entry : entries )
  {
    if( entry.ip().protocol() == QAbstractSocket::IPv4Protocol )
      return entry;
  }

  for( const QNetworkAddressEntry& entry : entries )
  {
    if( entry.ip().protocol() == QAbstractSocket::IPv6Protocol && !entry.ip().isLinkLocal() )
      return entry;
  }

  return entries.isEmpty() ? QNetworkAddressEntry() : entries.first();
}

JoinedNetwork subnetFallbackNetwork( const QNetworkInterface& network_interface )
{
  const QString subnet = subnetText( preferredEntry( network_interface ) );
  const QString interface_name = interfaceKindName( network_interface );

  JoinedNetwork network;
  network.interfaceIndex = network_interface.index();
  network.interfaceType = network_interface.type();
  network.addressEntries = network_interface.addressEntries();
  network.name = subnet.isEmpty() ? interface_name : interface_name + QStringLiteral( " (" ) + subnet + QLatin1Char( ')' );
  if( !subnet.isEmpty() )
    network.networkId = c_subnetPrefix + normalizedHardwareAddress( network_interface.hardwareAddress() ) + QLatin1Char( '/' ) + subnet;
  return network;
}

} // namespace NetworkFingerprint
