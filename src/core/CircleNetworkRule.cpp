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


#include "CircleNetworkRule.h"

#include <QNetworkInterface>
#include <QUdpSocket>

namespace
{
/** Any port: a UDP socket that connects sends nothing, it only asks the system for a route. */
constexpr quint16 c_routeQueryPort = 9;

/** An IPv4-mapped IPv6 address as the IPv4 one, so an interface's entry matches it. */
QHostAddress normalized( const QHostAddress& address )
{
  bool is_ipv4 = false;
  const quint32 ipv4 = address.toIPv4Address( &is_ipv4 );
  return is_ipv4 ? QHostAddress( ipv4 ) : address;
}

QString systemInterfaceNameOfIndex( int interface_index )
{
  return interface_index > 0 ? QNetworkInterface::interfaceNameFromIndex( interface_index ) : QString();
}

QString systemInterfaceNameOwning( const QHostAddress& local_address )
{
  const QHostAddress wanted = normalized( local_address );
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
    for( const QNetworkAddressEntry& entry : entries )
    {
      if( normalized( entry.ip() ) == wanted )
        return network_interface.name();
    }
  }
  return QString();
}

QHostAddress systemSourceTowards( const QHostAddress& destination )
{
  // **Deliberately a connected UDP socket**: connect() on a datagram socket
  // sends nothing and returns at once, and the address the system bound it
  // to is the one its routing table picks for that destination.
  QUdpSocket socket;
  socket.connectToHost( destination, c_routeQueryPort );
  return socket.state() == QAbstractSocket::ConnectedState ? socket.localAddress() : QHostAddress();
}
} // anonymous namespace

CircleNetworkRule::CircleNetworkRule()
  : CircleNetworkRule( {}, true )
{
}

CircleNetworkRule::CircleNetworkRule( QList<Network> networks, bool vpn_private, SystemLookups lookups )
  : m_networks( std::move( networks ) ), m_vpnPrivate( vpn_private ), m_lookups( std::move( lookups ) )
{
  if( !m_lookups.interfaceNameOfIndex )
    m_lookups.interfaceNameOfIndex = systemInterfaceNameOfIndex;
  if( !m_lookups.interfaceNameOwning )
    m_lookups.interfaceNameOwning = systemInterfaceNameOwning;
  if( !m_lookups.sourceTowards )
    m_lookups.sourceTowards = systemSourceTowards;
}

bool CircleNetworkRule::isVpnInterfaceName( const QString& name )
{
  return name.startsWith( QLatin1String( "tun" ), Qt::CaseInsensitive ) || name.startsWith( QLatin1String( "utun" ), Qt::CaseInsensitive )
         || name.startsWith( QLatin1String( "wg" ), Qt::CaseInsensitive );
}

bool CircleNetworkRule::countsOnInterface( int interface_index ) const
{
  if( interface_index <= 0 )
    return false;
  if( m_everyNetwork )
    return true;
  for( const Network& network : m_networks )
  {
    if( network.interfaceIndex == interface_index )
      return network.isPrivate;
  }
  return m_vpnPrivate && isVpnInterfaceName( m_lookups.interfaceNameOfIndex( interface_index ) );
}

bool CircleNetworkRule::countsFromLocalAddress( const QHostAddress& local_address ) const
{
  const QHostAddress wanted = normalized( local_address );
  if( wanted.isNull() )
    return false;
  // **Loopback always counts**: it is this machine, Private as for
  // isPrivateTowards(). A link over it -- two instances on one computer,
  // or a peer found by a discovery that hands out 127.0.0.1 -- must carry
  // the circles its twin over the LAN carries, or it is judged on none.
  if( wanted.isLoopback() )
    return true;
  if( m_everyNetwork )
    return true;
  for( const Network& network : m_networks )
  {
    for( const QNetworkAddressEntry& entry : network.addressEntries )
    {
      if( normalized( entry.ip() ) == wanted )
        return network.isPrivate;
    }
  }
  return m_vpnPrivate && isVpnInterfaceName( m_lookups.interfaceNameOwning( wanted ) );
}

bool CircleNetworkRule::isPrivateTowards( const QHostAddress& destination ) const
{
  const QHostAddress source = normalized( m_lookups.sourceTowards( normalized( destination ) ) );
  if( source.isNull() )
    return false;
  if( source.isLoopback() )
    return true;
  for( const Network& network : m_networks )
  {
    for( const QNetworkAddressEntry& entry : network.addressEntries )
    {
      if( normalized( entry.ip() ) == source )
        return network.isPrivate;
    }
  }
  return m_vpnPrivate && isVpnInterfaceName( m_lookups.interfaceNameOwning( source ) );
}

bool CircleNetworkRule::countsTowards( const QHostAddress& destination ) const
{
  return countsFromLocalAddress( m_lookups.sourceTowards( normalized( destination ) ) );
}

bool CircleNetworkRule::countsTowards( const QHostAddress& destination, QHash<QHostAddress, bool>& by_source ) const
{
  const QHostAddress source = normalized( m_lookups.sourceTowards( normalized( destination ) ) );
  const auto known = by_source.constFind( source );
  if( known != by_source.constEnd() )
    return known.value();
  const bool counts = countsFromLocalAddress( source );
  by_source.insert( source, counts );
  return counts;
}

bool CircleNetworkRule::countsOnEveryNetwork() const noexcept
{
  return m_everyNetwork;
}

void CircleNetworkRule::setCountsOnEveryNetwork( bool every_network ) noexcept
{
  m_everyNetwork = every_network;
}

CircleNetworkRule CircleNetworkRule::forDiscovery() const
{
  CircleNetworkRule pinned = *this;
  pinned.m_vpnPrivate = true;
  pinned.m_everyNetwork = false;
  return pinned;
}
