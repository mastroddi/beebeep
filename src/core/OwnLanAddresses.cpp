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
#include "OwnLanAddresses.h"
#include "NetworkInterfaceFilter.h"

#include <QNetworkInterface>

QList<QNetworkAddressEntry> OwnLanAddresses::read( const QList<QNetworkInterface>& network_interfaces )
{
  QList<QNetworkAddressEntry> addresses;
  for( const QNetworkInterface& network_interface : network_interfaces )
  {
    if( !NetworkInterfaceFilter::isPeerInterface( network_interface ) )
      continue;
    const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
    for( const QNetworkAddressEntry& entry : entries )
    {
      const QHostAddress ip = entry.ip();
      const bool is_ip = ip.protocol() == QAbstractSocket::IPv4Protocol || ip.protocol() == QAbstractSocket::IPv6Protocol;
      if( is_ip && !ip.isLoopback() && !ip.isLinkLocal() && entry.prefixLength() >= 0 )
        addresses.append( entry );
    }
  }
  return addresses;
}
