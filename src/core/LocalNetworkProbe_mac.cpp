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

#include "LocalNetworkProbe.h"
#include "NetworkFingerprint.h"

#include <QHash>
#include <QHostAddress>
#include "RouterHardwareAddress.h"
#include "SystemConfigurationState.h"

#include <QNetworkInterface>
#include <QUdpSocket>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <optional>

namespace
{

/** See LocalNetworkProbe_linux.cpp's own c_discardPort. */
constexpr quint16 c_discardPort = 9;

/** Darwin pads every sockaddr in a routing message to a multiple of sizeof(uint32_t) (xnu's ROUNDUP); a zero length still takes one slot. */
std::size_t roundUp( std::size_t length )
{
  return length > 0 ? 1 + ( ( length - 1 ) | ( sizeof( uint32_t ) - 1 ) ) : sizeof( uint32_t );
}

/** Returns the IPv4 routing table entries carrying route_flags, as the raw sequence of rt_msghdr messages sysctl() hands back. */
QByteArray routeDump( int route_flags )
{
  int mib[ 6 ] = { CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, route_flags };
  std::size_t needed = 0;
  if( sysctl( mib, 6, nullptr, &needed, nullptr, 0 ) < 0 || needed == 0 )
    return QByteArray();

  // The table may grow between the two calls.
  needed += needed / 4;
  QByteArray buffer( static_cast<qsizetype>( needed ), Qt::Uninitialized );
  if( sysctl( mib, 6, buffer.data(), &needed, nullptr, 0 ) < 0 )
    return QByteArray();

  buffer.truncate( static_cast<qsizetype>( needed ) );
  return buffer;
}

/** True if the sockaddr at sa (sa_len bytes) holds an all-zero IPv4 netmask; Darwin often shortens or zero-lengths it. */
bool isZeroNetmask( const char* sa, std::size_t sa_len )
{
  const std::size_t address_offset = offsetof( sockaddr_in, sin_addr );
  for( std::size_t i = address_offset; i < sa_len; ++i )
  {
    if( sa[ i ] != 0 )
      return false;
  }
  return true;
}

/** Returns the IPv4 default gateway of each interface, keyed by interface index; the first default route listed per interface wins. */
QHash<int, QHostAddress> defaultGateways()
{
  QHash<int, QHostAddress> gateways;
  const QByteArray dump = routeDump( RTF_GATEWAY );
  const char* cursor = dump.constData();
  const char* const end = cursor + dump.size();

  while( cursor + sizeof( rt_msghdr ) <= end )
  {
    rt_msghdr header{};
    std::memcpy( &header, cursor, sizeof( header ) );
    if( header.rtm_msglen == 0 || cursor + header.rtm_msglen > end )
      break;

    if( header.rtm_version != RTM_VERSION )
    {
      cursor += header.rtm_msglen;
      continue;
    }

    const char* const next = cursor + header.rtm_msglen;
    const char* sa_cursor = cursor + sizeof( rt_msghdr );
    bool destination_is_default = false;
    bool mask_is_zero = true;
    QHostAddress gateway;

    for( int i = 0; i < RTAX_MAX && sa_cursor < next; ++i )
    {
      if( !( header.rtm_addrs & ( 1 << i ) ) )
        continue;

      sockaddr sa_header{};
      std::memcpy( &sa_header, sa_cursor, std::min<std::size_t>( sizeof( sa_header ), static_cast<std::size_t>( next - sa_cursor ) ) );
      const std::size_t sa_len = sa_header.sa_len;
      if( sa_cursor + sa_len > next )
        break;

      if( ( i == RTAX_DST || i == RTAX_GATEWAY ) && sa_header.sa_family == AF_INET && sa_len >= sizeof( sockaddr_in ) )
      {
        sockaddr_in address;
        std::memcpy( &address, sa_cursor, sizeof( address ) );
        if( i == RTAX_DST )
          destination_is_default = address.sin_addr.s_addr == 0;
        else
          gateway = QHostAddress( ntohl( address.sin_addr.s_addr ) );
      }
      else if( i == RTAX_NETMASK )
      {
        mask_is_zero = isZeroNetmask( sa_cursor, sa_len );
      }

      sa_cursor += roundUp( sa_len );
    }

    if( destination_is_default && mask_is_zero && !gateway.isNull() && !gateways.contains( header.rtm_index ) )
      gateways.insert( header.rtm_index, gateway );

    cursor = next;
  }
  return gateways;
}

/** Returns the MAC address the ARP cache holds for ip on interface_index, lowercased; empty if absent or not yet resolved. */
QString arpHardwareAddress( const QHostAddress& ip, int interface_index )
{
  const QByteArray dump = routeDump( RTF_LLINFO );
  const char* cursor = dump.constData();
  const char* const end = cursor + dump.size();
  const quint32 wanted_ip = ip.toIPv4Address();

  while( cursor + sizeof( rt_msghdr ) <= end )
  {
    rt_msghdr header{};
    std::memcpy( &header, cursor, sizeof( header ) );
    if( header.rtm_msglen == 0 || cursor + header.rtm_msglen > end )
      break;

    if( header.rtm_version != RTM_VERSION )
    {
      cursor += header.rtm_msglen;
      continue;
    }

    const char* const next = cursor + header.rtm_msglen;
    const char* const sin_cursor = cursor + sizeof( rt_msghdr );
    if( sin_cursor + sizeof( sockaddr_in ) <= next )
    {
      // An ARP entry is an rt_msghdr, a sockaddr_inarp (laid out like
      // sockaddr_in at its start), then the sockaddr_dl with the MAC.
      sockaddr_in address;
      std::memcpy( &address, sin_cursor, sizeof( address ) );
      const char* const dl_cursor = sin_cursor + roundUp( address.sin_len );

      if( address.sin_family == AF_INET && ntohl( address.sin_addr.s_addr ) == wanted_ip && header.rtm_index == interface_index
          && dl_cursor + offsetof( sockaddr_dl, sdl_data ) <= next )
      {
        sockaddr_dl link{};
        std::memcpy( &link, dl_cursor, std::min<std::size_t>( sizeof( link ), static_cast<std::size_t>( next - dl_cursor ) ) );
        const char* const mac = dl_cursor + offsetof( sockaddr_dl, sdl_data ) + link.sdl_nlen;
        if( link.sdl_family != AF_LINK || link.sdl_alen != 6 || mac + 6 > next )
          return QString();

        return QString::fromLatin1( QByteArray( mac, 6 ).toHex( ':' ) );
      }
    }

    cursor = next;
  }
  return QString();
}

/** See LocalNetworkProbe_linux.cpp's own pokeGateway(). */
void pokeGateway( const QHostAddress& gateway )
{
  QUdpSocket socket;
  socket.writeDatagram( QByteArray(), gateway, c_discardPort );
}

}

QList<JoinedNetwork> LocalNetworkProbe::joinedNetworks()
{
  const QHash<int, QHostAddress> gateways = defaultGateways();
  // Read at most once a call, and only when the neighbour cache gave nothing.
  std::optional<QList<QVariantMap>> service_states;

  QList<JoinedNetwork> networks;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkFingerprint::isUsableInterface( network_interface ) )
      continue;

    JoinedNetwork network = NetworkFingerprint::subnetFallbackNetwork( network_interface );
    const auto gateway = gateways.constFind( network_interface.index() );
    if( gateway != gateways.cend() )
    {
      QString hardware_address = arpHardwareAddress( gateway.value(), network_interface.index() );
      // **Deliberately a second way to the same MAC**: macOS 27 scrubs the
      // neighbour cache the routing sysctl reads for this process, a
      // privacy hardening of the system's own, while its configuration
      // daemon still publishes the resolved router of each service. Those
      // keys are not in a public schema: the day one goes empty, the
      // network is held unidentified and the gateway poked, as before.
      if( hardware_address.isEmpty() )
      {
        if( !service_states )
          service_states = SystemConfigurationState::serviceIPv4States();
        hardware_address = RouterHardwareAddress::fromServiceStates( *service_states, network_interface.name(), gateway.value() );
      }
      network.networkId = NetworkFingerprint::fromGatewayHardwareAddress( hardware_address );
      if( network.networkId.isEmpty() )
        pokeGateway( gateway.value() );
    }
    networks.append( network );
  }
  return networks;
}
