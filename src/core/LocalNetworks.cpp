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

#include "LocalNetworks.h"
#include "Log.h"

#include <QNetworkInterface>


namespace
{

/** True if the two lists describe the same networks, so a UI list built on them would not change. */
bool sameJoinedNetworks( const QList<JoinedNetwork>& left, const QList<JoinedNetwork>& right )
{
  if( left.size() != right.size() )
    return false;

  for( qsizetype i = 0; i < left.size(); ++i )
  {
    const JoinedNetwork& a = left.at( i );
    const JoinedNetwork& b = right.at( i );
    if( a.networkId != b.networkId || a.name != b.name || a.interfaceIndex != b.interfaceIndex || a.interfaceType != b.interfaceType
        || a.addressEntries != b.addressEntries || a.systemCategory != b.systemCategory )
      return false;
  }
  return true;
}

/** True if address (already unmapped from IPv4-mapped IPv6) is inside one of network's address entries. */
bool networkContainsAddress( const JoinedNetwork& network, const QHostAddress& address )
{
  const QString scope_id = address.scopeId();
  if( address.protocol() == QAbstractSocket::IPv6Protocol && address.isLinkLocal() && !scope_id.isEmpty()
      && scope_id != QNetworkInterface::interfaceNameFromIndex( network.interfaceIndex )
      && scope_id != QString::number( network.interfaceIndex ) )
    return false;

  QHostAddress unscoped_address = address;
  unscoped_address.setScopeId( QString() );

  for( const QNetworkAddressEntry& entry : network.addressEntries )
  {
    QHostAddress entry_address = entry.ip();
    if( entry_address.protocol() != unscoped_address.protocol() )
      continue;

    entry_address.setScopeId( QString() );
    const int prefix_length = entry.prefixLength();
    if( prefix_length >= 0 && unscoped_address.isInSubnet( entry_address, prefix_length ) )
      return true;
  }
  return false;
}

}

LocalNetworks::LocalNetworks( QObject* parent )
 : QObject( parent )
{
  setObjectName( "LocalNetworks" );
}

bool LocalNetworks::isLinkLocalOnly( const JoinedNetwork& network )
{
  if( network.addressEntries.isEmpty() )
    return false;

  for( const QNetworkAddressEntry& entry : network.addressEntries )
  {
    if( !entry.ip().isLinkLocal() )
      return false;
  }
  return true;
}

void LocalNetworks::setProbe( LocalNetworkProbeInterface* probe )
{
  mp_probe = probe;
  if( mp_probe )
    mp_probe->setIdentificationHoldSecs( m_config.networkIdentificationHoldSecs );
}

void LocalNetworks::setConfig( const LocalNetworksConfig& config )
{
  m_config = config;
  if( mp_probe )
    mp_probe->setIdentificationHoldSecs( m_config.networkIdentificationHoldSecs );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "holds a network the system is still identifying for" << m_config.networkIdentificationHoldSecs << "s";
}

void LocalNetworks::start()
{
  m_started = true;
  refresh();
}

void LocalNetworks::refresh()
{
  if( !m_started || !mp_probe )
    return;

  const QList<JoinedNetwork> joined_networks = mp_probe->joinedNetworks();
  if( sameJoinedNetworks( m_joinedNetworks, joined_networks ) )
    return;
  m_joinedNetworks = joined_networks;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "this machine is on" << m_joinedNetworks.size() << "network(s)";
  emit joinedNetworksChanged();
}

QString LocalNetworks::networkIdForAddress( const QHostAddress& peer_address ) const
{
  QHostAddress address = peer_address;
  bool is_ipv4 = false;
  const quint32 ipv4_address = address.toIPv4Address( &is_ipv4 );
  if( is_ipv4 )
    address = QHostAddress( ipv4_address );

  for( const JoinedNetwork& network : m_joinedNetworks )
  {
    if( networkContainsAddress( network, address ) )
      return network.networkId;
  }
  return QString();
}
