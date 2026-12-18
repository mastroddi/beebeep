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

#include "ListedHostsPolicy.h"
#include "NetworkAddress.h"

#include <algorithm>

namespace
{
/** @brief address as two addresses of one host compare: an IPv4-mapped IPv6 form folded to IPv4, an IPv6 scope dropped. */
QHostAddress comparable( const QHostAddress& address )
{
  QHostAddress plain = NetworkAddress::normalizedHostAddress( address );
  plain.setScopeId( QString() );
  return plain;
}

bool holds( const QList<QHostAddress>& addresses, const QHostAddress& plain )
{
  return std::ranges::any_of( addresses, [ &plain ]( const QHostAddress& listed ) { return comparable( listed ) == plain; } );
}
} // namespace

ListedHostsPolicy::ListedHostsPolicy( const HostsPolicy& policy, const QList<HostToContact>& administrator_hosts )
 : m_policy( policy )
{
  for( const HostToContact& host : administrator_hosts )
  {
    if( host.way == HostToContact::Way::Subnet )
      m_subnets.append( { QHostAddress( host.endpoint.host ), host.prefixLength } );
    else if( host.endpoint.isLiteralAddress() )
      m_addresses.append( comparable( QHostAddress( host.endpoint.host ) ) );
    else
      m_lookedUpByName.insert( host.endpoint.host.toLower(), QList<QHostAddress>() );
  }
}

bool ListedHostsPolicy::allowsLinkWith( const QHostAddress& address ) const
{
  return !m_policy.acceptOnlyFromListed || isListed( address );
}

bool ListedHostsPolicy::allowsAnnounceTo( const QHostAddress& address ) const
{
  if( !m_policy.acceptOnlyFromListed && !m_policy.announceOnlyToListed )
    return true;
  return isListed( address );
}

bool ListedHostsPolicy::isListed( const QHostAddress& address ) const
{
  const QHostAddress plain = comparable( address );
  if( plain.isNull() )
    return false;
  if( holds( m_addresses, plain ) )
    return true;
  if( std::ranges::any_of( m_subnets, [ &plain ]( const QPair<QHostAddress, int>& subnet ) { return plain.isInSubnet( subnet ); } ) )
    return true;
  return std::ranges::any_of( m_lookedUpByName, [ &plain ]( const QList<QHostAddress>& addresses ) { return holds( addresses, plain ); } );
}

void ListedHostsPolicy::noteLookedUp( const QString& host_name, const QList<QHostAddress>& addresses )
{
  const auto it = m_lookedUpByName.find( host_name.toLower() );
  if( it != m_lookedUpByName.end() )
    *it = addresses;
}

void ListedHostsPolicy::forgetLookups()
{
  for( QList<QHostAddress>& addresses : m_lookedUpByName )
    addresses.clear();
}

void ListedHostsPolicy::keepLookupsOf( const ListedHostsPolicy& other )
{
  for( auto it = m_lookedUpByName.begin(); it != m_lookedUpByName.end(); ++it )
    *it = other.m_lookedUpByName.value( it.key(), *it );
}
