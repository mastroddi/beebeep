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


#include "AddedAddresses.h"
#include "SmartUnicastAnnounce.h"

#include <QHostAddress>

#include <algorithm>

namespace
{
/** @brief Whether wider is a network that holds every address of host, itself a network. */
bool holdsNetwork( const HostToContact& wider, const HostToContact& host )
{
  return wider.way == HostToContact::Way::Subnet && host.way == HostToContact::Way::Subnet && wider.prefixLength <= host.prefixLength
      && QHostAddress( host.endpoint.host ).isInSubnet( QHostAddress( wider.endpoint.host ), wider.prefixLength );
}

/** @brief The /24s a saved list may hold, whatever the cap in force: the line count alone bounds nothing. */
constexpr int c_maxSavedNetworks = 1024;
} // namespace

AddedAddresses AddedAddresses::fromLines( const QStringList& lines, int* left_out )
{
  AddedAddresses addresses;
  int refused = 0;
  for( const QString& line : lines )
  {
    QString refusal;
    const HostToContact host = HostToContact::fromLine( line, &refusal );
    // Only what the page itself could have added: a computer to dial, a private network.
    const bool is_ours = refusal.isEmpty()
                         && ( host.way == HostToContact::Way::Dial
                              || ( host.way == HostToContact::Way::Subnet && SmartUnicastAnnounce::isPrivateSubnet( QHostAddress( host.endpoint.host ), host.prefixLength ) ) );
    if( !is_ours || addresses.add( host, c_maxSavedNetworks ) != Added::New )
      ++refused;
  }
  if( left_out != nullptr )
    *left_out = refused;
  return addresses;
}

QStringList AddedAddresses::toLines() const
{
  QStringList lines;
  for( const HostToContact& host : m_hosts )
    lines.append( host.toLine() );
  return lines;
}

AddedAddresses::Added AddedAddresses::add( const HostToContact& host, int networks_left )
{
  if( std::ranges::any_of( m_hosts, [ &host ]( const HostToContact& added ) { return added.isSameAs( host ) || holdsNetwork( added, host ); } ) )
    return Added::AlreadyThere;
  if( host.way == HostToContact::Way::Subnet )
  {
    if( networks() + host.networks() > networks_left )
      return Added::NetworksFull;
  }
  else if( std::ranges::count_if( m_hosts, []( const HostToContact& added ) { return added.way != HostToContact::Way::Subnet; } ) >= c_maxUsers )
  {
    return Added::UsersFull;
  }
  m_hosts.append( host );
  return Added::New;
}

bool AddedAddresses::remove( const HostToContact& host )
{
  return m_hosts.removeIf( [ &host ]( const HostToContact& added ) { return added.isSameAs( host ); } ) > 0;
}

int AddedAddresses::networks() const noexcept
{
  int networks = 0;
  for( const HostToContact& host : m_hosts )
    networks += host.networks();
  return networks;
}
