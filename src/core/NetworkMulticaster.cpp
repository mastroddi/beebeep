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

#include "NetworkMulticaster.h"
#include "Log.h"
#include "NetworkDiscoveryProtocol.h"
#include "NetworkInterfaceFilter.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyCodec.h"
#endif

#include <QNetworkDatagram>
#include <QNetworkInterface>

#include <algorithm>

namespace
{

constexpr int c_maxDatagramsPerReadyRead = 64;

} // anonymous namespace

NetworkMulticaster::NetworkMulticaster( QObject* parent )
  : QObject( parent )
{
  setObjectName( "NetworkMulticaster" );

  // m_socket/m_socketV6 are plain value members, not heap-allocated with
  // `this` passed to their constructor -- see NetworkBroadcaster's own
  // identical comment on why setParent() is still needed for moveToThread()
  // to cascade to them.
  m_socket.setParent( this );
  m_socketV6.setParent( this );

  connect( &m_socket, &QUdpSocket::readyRead, this, &NetworkMulticaster::onReadyRead );
  connect( &m_socketV6, &QUdpSocket::readyRead, this, &NetworkMulticaster::onReadyReadV6 );
}

bool NetworkMulticaster::isMulticastInterface( const QString& name, QNetworkInterface::InterfaceFlags flags, QNetworkInterface::InterfaceType type,
                                               const QString& human_readable_name )
{
  return ( flags & QNetworkInterface::CanMulticast ) && NetworkInterfaceFilter::isPeerInterface( name, flags, type, human_readable_name );
}

bool NetworkMulticaster::startMulticasting( quint16 announce_port, quint16 multicast_port, const QHostAddress& group_address )
{
  m_announcePort = announce_port;
  m_multicastPort = multicast_port;
  m_groupAddress = group_address;
  m_joinedGroup = false;

  if( !m_socket.bind( QHostAddress::AnyIPv4, m_multicastPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind multicast port" << m_multicastPort;
    return false;
  }

  if( m_socket.joinMulticastGroup( m_groupAddress ) )
  {
    m_joinedGroup = true;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "joined multicast group" << qPrintable( m_groupAddress.toString() )
                          << "on port" << m_multicastPort;
  }
  else
  {
    // Not fatal -- see the class comment. This instance can still send to
    // the group (and be found that way by a peer that did join), it will
    // simply never itself receive an announcement back over multicast.
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to join multicast group" << qPrintable( m_groupAddress.toString() )
                            << "-- this instance will not receive multicast announcements";
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "bound UDP socket on port" << m_multicastPort;

  // IPv6 side: a separate socket, and -- unlike the single join just above
  // -- one join call per real interface, since a link-local group join is
  // meaningless without naming which interface it's scoped to. Bind/join
  // failure here is a warning only, exactly like the IPv4 case above; see
  // the class comment for why both sides tolerate it identically.
  startIPv6Side();
  return true;
}

bool NetworkMulticaster::startMulticastingIPv6( quint16 announce_port, quint16 multicast_port )
{
  m_announcePort = announce_port;
  m_multicastPort = multicast_port;
  if( !startIPv6Side() )
    return false;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "bound for IPv6 multicast only";
  return true;
}

bool NetworkMulticaster::startIPv6Side()
{
  m_groupAddressV6 = QHostAddress( QLatin1String( NetworkDefaults::c_multicastGroupAddressV6 ) );
  m_joinedInterfacesV6.clear();

  if( !m_socketV6.bind( QHostAddress::AnyIPv6, m_multicastPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind IPv6 multicast port" << m_multicastPort
                            << "-- this instance will neither send nor receive IPv6 multicast announcements";
    return false;
  }

  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& iface : interfaces )
  {
    if( !isMulticastInterface( iface.name(), iface.flags(), iface.type(), iface.humanReadableName() ) )
      continue;

    if( m_socketV6.joinMulticastGroup( m_groupAddressV6, iface ) )
    {
      m_joinedInterfacesV6.append( iface );
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "joined IPv6 multicast group" << qPrintable( m_groupAddressV6.toString() )
                            << "on interface" << qPrintable( iface.name() );
    }
  }

  if( m_joinedInterfacesV6.isEmpty() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to join IPv6 multicast group" << qPrintable( m_groupAddressV6.toString() )
                            << "on any interface -- this instance will not send or receive IPv6 multicast announcements";
  return true;
}

void NetworkMulticaster::stopMulticasting()
{
  if( m_joinedGroup )
    m_socket.leaveMulticastGroup( m_groupAddress );
  m_socket.close();
  m_joinedGroup = false;

  for( const QNetworkInterface& iface : m_joinedInterfacesV6 )
    m_socketV6.leaveMulticastGroup( m_groupAddressV6, iface );
  m_joinedInterfacesV6.clear();
  m_socketV6.close();
}

bool NetworkMulticaster::writeDatagram( const QByteArray& datagram, const QByteArray& with_circles, const std::function<bool( int )>& circles_count_on )
{
  if( !isActive() && !isActiveV6() )
    return false;

  const bool per_interface = !with_circles.isEmpty() && circles_count_on;
  if( isActive() && !per_interface )
    m_socket.writeDatagram( datagram, m_groupAddress, m_multicastPort );
  else if( isActive() )
  {
    // One write per interface with an IPv4 address, out through it: each
    // network hears the variant its class asks for, not the one the
    // system's default multicast route would carry everywhere.
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for( const QNetworkInterface& iface : interfaces )
    {
      if( !isMulticastInterface( iface.name(), iface.flags(), iface.type(), iface.humanReadableName() ) )
        continue;
      const QList<QNetworkAddressEntry> entries = iface.addressEntries();
      const bool has_ipv4 = std::ranges::any_of( entries, []( const QNetworkAddressEntry& entry ) { return entry.ip().protocol() == QAbstractSocket::IPv4Protocol; } );
      if( !has_ipv4 )
        continue;
      m_socket.setMulticastInterface( iface );
      m_socket.writeDatagram( circles_count_on( iface.index() ) ? with_circles : datagram, m_groupAddress, m_multicastPort );
    }
    m_socket.setMulticastInterface( QNetworkInterface() );
  }

  // A link-local group means nothing without an outgoing interface: once
  // per interface the IPv6 side joined.
  for( const QNetworkInterface& iface : m_joinedInterfacesV6 )
  {
    QNetworkDatagram network_datagram( per_interface && circles_count_on( iface.index() ) ? with_circles : datagram, m_groupAddressV6, m_multicastPort );
    network_datagram.setInterfaceIndex( iface.index() );
    m_socketV6.writeDatagram( network_datagram );
  }
  return true;
}

UnicastWriteResult NetworkMulticaster::writeUnicast( const QByteArray& datagram, const QHostAddress& address, quint16 port )
{
  const bool v6 = address.protocol() == QAbstractSocket::IPv6Protocol;
  if( v6 ? !isActiveV6() : !isActive() )
    return UnicastWriteResult::NotTried;
  QUdpSocket& socket = v6 ? m_socketV6 : m_socket;
  return socket.writeDatagram( datagram, address, port ) == datagram.size() ? UnicastWriteResult::Sent : UnicastWriteResult::Lost;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void NetworkMulticaster::writeLegacyAnnounce()
{
  if( isActive() && m_legacyAnnounceEnabled )
    m_socket.writeDatagram( LegacyCodec::beepDatagram( m_announcePort, m_groupAddress.toString() ), m_groupAddress, m_multicastPort );
}

bool NetworkMulticaster::isOwnLegacyAnnounce( const QHostAddress& sender_address, quint16 announced_port ) const
{
  if( announced_port != m_announcePort )
    return false;

  const QList<QHostAddress> local_addresses = QNetworkInterface::allAddresses();
  return local_addresses.contains( sender_address );
}
#endif

void NetworkMulticaster::onReadyRead()
{
  processPendingDatagrams( m_socket );
}

void NetworkMulticaster::onReadyReadV6()
{
  processPendingDatagrams( m_socketV6 );
}

void NetworkMulticaster::processPendingDatagrams( QUdpSocket& socket )
{
  for( int datagrams_processed = 0; datagrams_processed < c_maxDatagramsPerReadyRead && socket.hasPendingDatagrams(); ++datagrams_processed )
  {
    const QNetworkDatagram datagram = socket.receiveDatagram();
    if( !datagram.isValid() )
      continue;

    const QByteArray data = datagram.data();
    if( NetworkDiscoveryProtocol::hasMagic( data ) )
    {
      emit datagramReceived( data, datagram.senderAddress(), static_cast<quint16>( datagram.senderPort() ), static_cast<int>( datagram.interfaceIndex() ),
                             datagram.destinationAddress() );
      continue;
    }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    quint16 announced_port = 0;
    if( m_legacyAnnounceEnabled && LegacyCodec::listenerPortFromBeepDatagram( data, announced_port ) && !isOwnLegacyAnnounce( datagram.senderAddress(), announced_port ) )
      emit legacyPeerFound( NetworkAddress( datagram.senderAddress(), announced_port ) );
#endif
  }

  if( socket.hasPendingDatagrams() )
  {
    QUdpSocket* socket_ptr = &socket; // captured by pointer, not by reference, into the queued lambda below
    QMetaObject::invokeMethod( this, [ this, socket_ptr ]() { processPendingDatagrams( *socket_ptr ); }, Qt::QueuedConnection );
  }
}
