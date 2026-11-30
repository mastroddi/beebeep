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


#include "SmartHostAddressChoice.h"
#include "NetworkAddress.h"

#include <algorithm>

namespace
{
/** @brief address without its IPv6 scope and in its plain IPv4 form when IPv4-mapped: what two names for one host have in common. */
QHostAddress comparable( const QHostAddress& address )
{
  QHostAddress plain = NetworkAddress::normalizedHostAddress( address );
  plain.setScopeId( QString() );
  return plain;
}
} // namespace

QHostAddress SmartHostAddressChoice::choose( const QList<QHostAddress>& resolved, bool prefer_ipv6, const QList<QHostAddress>& own_addresses )
{
  QHostAddress other_family;
  for( const QHostAddress& candidate : resolved )
  {
    const QHostAddress address = NetworkAddress::normalizedHostAddress( candidate );
    if( address.isNull() )
      continue;
    if( address.protocol() == QAbstractSocket::IPv6Protocol && address.isLinkLocal() && address.scopeId().isEmpty() )
      continue; // no interface to send it from
    if( isOwnAddress( address, own_addresses ) )
      continue;

    const bool is_ipv6 = address.protocol() == QAbstractSocket::IPv6Protocol;
    if( is_ipv6 == prefer_ipv6 )
      return address;
    if( other_family.isNull() )
      other_family = address;
  }
  return other_family;
}

bool SmartHostAddressChoice::isOwnAddress( const QHostAddress& address, const QList<QHostAddress>& own_addresses )
{
  const QHostAddress plain = comparable( address );
  return std::ranges::any_of( own_addresses, [ &plain ]( const QHostAddress& own ) { return comparable( own ) == plain; } );
}
