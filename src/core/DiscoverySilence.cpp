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


#include "DiscoverySilence.h"

#include <QNetworkInterface>

#include <algorithm>

namespace
{
/** The prefix of an IPv6 address, the rest zeroed: an interface identifier may carry the MAC (EUI-64). */
QHostAddress ipv6Prefix( const QHostAddress& address, int prefix_length )
{
  Q_IPV6ADDR bytes = address.toIPv6Address();
  const int kept = std::clamp( prefix_length, 0, 128 );
  for( int bit = kept; bit < 128; ++bit )
    bytes[ bit / 8 ] &= static_cast<quint8>( ~( 0x80u >> ( bit % 8 ) ) );
  return QHostAddress( bytes );
}

/** "10.20.0.0/16" for 10.20.30.40/16, "fe80::/64" for an IPv6 address: the subnet, never the host's own address. */
QString subnetText( const QList<QNetworkAddressEntry>& entries )
{
  for( const QNetworkAddressEntry& entry : entries )
  {
    if( entry.ip().protocol() != QAbstractSocket::IPv4Protocol || entry.prefixLength() < 0 )
      continue;
    const quint32 mask = entry.prefixLength() == 0 ? 0u : ~0u << ( 32 - entry.prefixLength() );
    return QStringLiteral( "%1/%2" ).arg( QHostAddress( entry.ip().toIPv4Address() & mask ).toString() ).arg( entry.prefixLength() );
  }
  for( const QNetworkAddressEntry& entry : entries )
  {
    if( entry.ip().protocol() == QAbstractSocket::IPv6Protocol && entry.prefixLength() >= 0 )
      return QStringLiteral( "%1/%2" ).arg( ipv6Prefix( entry.ip(), entry.prefixLength() ).toString() ).arg( entry.prefixLength() );
  }
  return QString(); // nothing but an address with no prefix: said by the interface's name alone
}
} // anonymous namespace

DiscoverySilence::DiscoverySilence( InterfaceNameOf interface_name_of )
  : m_interfaceNameOf( std::move( interface_name_of ) )
{
  if( !m_interfaceNameOf )
    m_interfaceNameOf = []( int index ) { return QNetworkInterface::interfaceNameFromIndex( index ); };
}

void DiscoverySilence::setEnabled( bool enabled ) noexcept
{
  m_enabled = enabled;
}

bool DiscoverySilence::isEnabled() const noexcept
{
  return m_enabled;
}

void DiscoverySilence::setRule( const CircleNetworkRule& rule )
{
  m_rule = rule.forDiscovery();
}

void DiscoverySilence::setJoinedNetworks( const QList<JoinedNetwork>& joined_networks )
{
  m_joinedNetworks = joined_networks;
}

bool DiscoverySilence::sendsOnInterface( int interface_index ) const
{
  return !m_enabled || m_rule.countsOnInterface( interface_index );
}

bool DiscoverySilence::sendsTowards( const QHostAddress& destination ) const
{
  return !m_enabled || m_rule.isPrivateTowards( destination );
}

bool DiscoverySilence::allowsBonjourRegistration() const
{
  return !m_enabled || std::ranges::all_of( m_joinedNetworks, [ this ]( const JoinedNetwork& network ) { return m_rule.countsOnInterface( network.interfaceIndex ); } );
}

QStringList DiscoverySilence::silencedNetworks() const
{
  QStringList named;
  if( !m_enabled )
    return named;
  for( const JoinedNetwork& network : m_joinedNetworks )
  {
    if( !m_rule.countsOnInterface( network.interfaceIndex ) )
      named.append( QStringLiteral( "%1 %2" ).arg( m_interfaceNameOf( network.interfaceIndex ), subnetText( network.addressEntries ) ) );
  }
  return named;
}
