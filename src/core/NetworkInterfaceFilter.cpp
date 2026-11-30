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

#include "NetworkInterfaceFilter.h"

#include <QLatin1String>
#include <QString>

namespace NetworkInterfaceFilter
{

bool isExcludedInterfaceName( const QString& name )
{
  static const char* const c_excludedPrefixes[] = {
    "docker", "veth", "virbr", "br-", "vboxnet", "vmnet",  // containers and virtual machines
    "tun", "utun", "ppp", "ipsec", "wg", "nordlynx",      // tunnels and VPNs
    "tailscale", "zt", "feth",                            // overlays: Tailscale, ZeroTier (Linux zt*, macOS feth*)
    "awdl", "llw",                                        // Apple's peer-to-peer radio
    "rmnet", "r_rmnet", "ccmni", "pdp_ip", "wwan", "v4-", // mobile data, and Android's CLAT
    "epdg", "dummy"                                       // a carrier's Wi-Fi calling tunnel; Linux's dummy device
  };
  const QString lower_name = name.toLower();
  for( const char* prefix : c_excludedPrefixes )
  {
    if( lower_name.startsWith( QLatin1String( prefix ) ) )
      return true;
  }
  return false;
}

bool isExcludedHumanReadableName( const QString& human_readable_name )
{
  const QString lower_name = human_readable_name.toLower();
  return lower_name.startsWith( QLatin1String( "tailscale" ) ) || lower_name.startsWith( QLatin1String( "zerotier" ) );
}

bool isNeverALanType( QNetworkInterface::InterfaceType type ) noexcept
{
  switch( type )
  {
  case QNetworkInterface::Virtual:
  case QNetworkInterface::Ppp:
  case QNetworkInterface::Slip:
  case QNetworkInterface::Phonet:
  case QNetworkInterface::Ieee80216:
    return true;
  default:
    return false;
  }
}

const char* refusal( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type, const QString& human_readable_name )
{
  if( !( flags & QNetworkInterface::IsUp ) )
    return "not up";
  if( !( flags & QNetworkInterface::IsRunning ) )
    return "not running";
  if( flags & QNetworkInterface::IsLoopBack )
    return "loopback";
  if( flags & QNetworkInterface::IsPointToPoint )
    return "a point-to-point link is never a local network";
  if( isNeverALanType( type ) )
    return "its kind is never a local network";
  if( isExcludedInterfaceName( name ) || isExcludedHumanReadableName( human_readable_name ) )
    return "its name is never a local network";
  return nullptr;
}

bool isPeerInterface( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type, const QString& human_readable_name )
{
  return refusal( name, flags, type, human_readable_name ) == nullptr;
}

bool isPeerInterface( const QNetworkInterface& network_interface )
{
  return isPeerInterface( network_interface.name(), network_interface.flags(), network_interface.type(), network_interface.humanReadableName() );
}

} // namespace NetworkInterfaceFilter
