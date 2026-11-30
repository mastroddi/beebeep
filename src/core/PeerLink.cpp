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

#include "PeerLink.h"

QString PeerLink::pathKey() const
{
  return interfaceName + QLatin1Char( '|' ) + remoteAddress.hostAddress().toString();
}

bool PeerLink::isOfOtherFamily( bool prefer_ipv6 ) const
{
  if( !remoteAddress.isHostAddressValid() )
    return false;
  return prefer_ipv6 ? remoteAddress.isIPv4Address() : remoteAddress.isIPv6Address();
}

QString PeerLink::className( Class link_class )
{
  switch( link_class )
  {
  case Class::Loopback:
    return QStringLiteral( "Loopback" );
  case Class::Ethernet:
    return QStringLiteral( "Ethernet" );
  case Class::WiFi:
    return QStringLiteral( "WiFi" );
  case Class::Bluetooth:
    return QStringLiteral( "Bluetooth" );
  case Class::Other:
    break;
  }
  return QStringLiteral( "Other" );
}
