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
#include "LinuxProcNetParser.h"
#include "NetworkFingerprint.h"

#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QUdpSocket>

namespace
{

/** The discard service: a datagram there is harmless whatever listens, and sending it makes the kernel resolve the gateway's MAC. */
constexpr quint16 c_discardPort = 9;

QByteArray readProcFile( const QString& path )
{
  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) )
    return QByteArray();

  return file.readAll();
}

/**
 * Sends one empty datagram to gateway so its MAC lands in the ARP cache.
 *
 * **Deliberately fire-and-forget**: the ARP cache is only read again on
 * the next joinedNetworks() call, which is when the network gets its id --
 * until then it stays unidentified, and unidentified counts as public.
 */
void pokeGateway( const QHostAddress& gateway )
{
  QUdpSocket socket;
  socket.writeDatagram( QByteArray(), gateway, c_discardPort );
}

}

QList<JoinedNetwork> LocalNetworkProbe::joinedNetworks()
{
  const QHash<QString, QHostAddress> gateways = LinuxProcNetParser::defaultGateways( readProcFile( QStringLiteral( "/proc/net/route" ) ) );
  const QByteArray arp_table = readProcFile( QStringLiteral( "/proc/net/arp" ) );

  QList<JoinedNetwork> networks;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkFingerprint::isUsableInterface( network_interface ) )
      continue;

    JoinedNetwork network = NetworkFingerprint::subnetFallbackNetwork( network_interface );
    const auto gateway = gateways.constFind( network_interface.name() );
    if( gateway != gateways.cend() )
    {
      network.networkId = NetworkFingerprint::fromGatewayHardwareAddress(
        LinuxProcNetParser::arpHardwareAddress( arp_table, gateway.value(), network_interface.name() ) );
      if( network.networkId.isEmpty() )
        pokeGateway( gateway.value() );
    }
    networks.append( network );
  }
  return networks;
}
