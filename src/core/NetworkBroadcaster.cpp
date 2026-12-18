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

#include "NetworkBroadcaster.h"
#include "Log.h"
#include "NetworkDiscoveryProtocol.h"
#include "NetworkInterfaceFilter.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyCodec.h"
#endif

#include <QNetworkDatagram>
#include <QNetworkInterface>

#include <algorithm>

#ifdef Q_OS_UNIX
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>

  #include <cerrno>
  #include <cstring>
#endif

namespace
{

constexpr int c_maxDatagramsPerReadyRead = 64;

} // anonymous namespace

NetworkBroadcaster::NetworkBroadcaster( QObject* parent )
  : QObject( parent )
{
  setObjectName( "NetworkBroadcaster" );

  // m_socket is a plain value member, not heap-allocated with `this` passed
  // to its constructor, so it has no QObject parent by default --
  // moveToThread() only ever cascades to real children, so without this it
  // would silently stay behind on whatever thread constructed this
  // NetworkBroadcaster instead of moving with it.
  m_socket.setParent( this );

  connect( &m_socket, &QUdpSocket::readyRead, this, &NetworkBroadcaster::onReadyRead );
}

bool NetworkBroadcaster::startBroadcasting( quint16 announce_port, quint16 broadcast_port )
{
  m_announcePort = announce_port;
  m_broadcastPort = broadcast_port;

  if( !m_socket.bind( QHostAddress::AnyIPv4, m_broadcastPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind broadcast port" << m_broadcastPort;
    return false;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "bound UDP discovery socket on port" << m_broadcastPort;
  return true;
}

void NetworkBroadcaster::stopBroadcasting()
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  listenToGroup( m_listenedGroup, {} );
#endif
  m_socket.close();
}

DiscoveryWriteCounts NetworkBroadcaster::writeDatagram( const std::function<QByteArray( int interface_index )>& datagram_for )
{
  DiscoveryWriteCounts counts;
  if( !isActive() || !datagram_for )
    return counts;

  // Per interface: its broadcast address hears its own datagram, or nothing where there is none.
  QList<QHostAddress> written;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkInterfaceFilter::isPeerInterface( network_interface ) )
      continue;
    const QByteArray chosen = datagram_for( network_interface.index() );
    if( chosen.isEmpty() )
      continue;
    const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
    for( const QNetworkAddressEntry& entry : entries )
    {
      const QHostAddress broadcast_address = entry.broadcast();
      if( broadcast_address.isNull() || written.contains( broadcast_address ) )
        continue;
      written.append( broadcast_address );
      countWrite( counts, m_socket.writeDatagram( chosen, broadcast_address, m_broadcastPort ), chosen, broadcast_address );
    }
  }
  return counts;
}

void NetworkBroadcaster::countWrite( DiscoveryWriteCounts& counts, qint64 written, const QByteArray& datagram, const QHostAddress& target )
{
  ++counts.tried;
  if( written == datagram.size() )
  {
    ++counts.sent;
    return;
  }
#ifdef Q_OS_UNIX
  // **Deliberately the system's own errno, not Qt's error**: QUdpSocket
  // reports every refused datagram as NetworkError with one generic text.
  // Only a failed write is sent once more, by hand on the same socket, to
  // read the errno: the unreachable host or network is the sign of
  // macOS's Local Network permission refused.
  sockaddr_in to{};
  to.sin_family = AF_INET;
  to.sin_port = htons( m_broadcastPort );
  to.sin_addr.s_addr = htonl( target.toIPv4Address() );
  const ssize_t resent = ::sendto( static_cast<int>( m_socket.socketDescriptor() ), datagram.constData(), static_cast<size_t>( datagram.size() ), 0,
                                   reinterpret_cast<const sockaddr*>( &to ), sizeof( to ) );
  if( resent == static_cast<ssize_t>( datagram.size() ) )
  {
    ++counts.sent;
    return;
  }
  const int error = resent < 0 ? errno : 0;
  if( error == EHOSTUNREACH || error == ENETUNREACH )
  {
    ++counts.unreachable;
    counts.lastErrorText = QStringLiteral( "%1 (errno %2)" ).arg( QString::fromLocal8Bit( std::strerror( error ) ) ).arg( error );
  }
#else
  Q_UNUSED( target ) // the errno that tells an unreachable network is POSIX's: never counted elsewhere
#endif
}

UnicastWriteResult NetworkBroadcaster::writeUnicast( const QByteArray& datagram, const QHostAddress& address, quint16 port )
{
  if( !isActive() || address.protocol() != QAbstractSocket::IPv4Protocol )
    return UnicastWriteResult::NotTried;
  return m_socket.writeDatagram( datagram, address, port ) == datagram.size() ? UnicastWriteResult::Sent : UnicastWriteResult::Lost;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void NetworkBroadcaster::writeLegacyAnnounce()
{
  if( !isActive() || !m_legacyAnnounceEnabled )
    return;

  const QList<QHostAddress> targets = localBroadcastAddresses();
  for( const QHostAddress& target : targets )
    m_socket.writeDatagram( LegacyCodec::beepDatagram( m_announcePort, target.toString() ), target, m_broadcastPort );
}

bool NetworkBroadcaster::writeLegacyUnicast( const QHostAddress& address, quint16 port )
{
  if( !isActive() || !m_legacyAnnounceEnabled || address.protocol() != QAbstractSocket::IPv4Protocol )
    return false;
  const QByteArray datagram = LegacyCodec::beepDatagram( m_announcePort, address.toString() );
  return m_socket.writeDatagram( datagram, address, port ) == datagram.size();
}

bool NetworkBroadcaster::isOwnLegacyAnnounce( const QHostAddress& sender_address, quint16 announced_port ) const
{
  if( announced_port != m_announcePort )
    return false;

  const QList<QHostAddress> local_addresses = QNetworkInterface::allAddresses();
  return local_addresses.contains( sender_address );
}
#endif

QList<QHostAddress> NetworkBroadcaster::localBroadcastAddresses()
{
  QList<QHostAddress> addresses;

  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkInterfaceFilter::isPeerInterface( network_interface ) )
      continue;

    const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
    for( const QNetworkAddressEntry& entry : entries )
    {
      const QHostAddress broadcast_address = entry.broadcast();
      if( !broadcast_address.isNull() && !addresses.contains( broadcast_address ) )
        addresses.append( broadcast_address );
    }
  }

  return addresses;
}

void NetworkBroadcaster::onReadyRead()
{
  for( int datagrams_processed = 0; datagrams_processed < c_maxDatagramsPerReadyRead && m_socket.hasPendingDatagrams(); ++datagrams_processed )
  {
    const QNetworkDatagram datagram = m_socket.receiveDatagram();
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

  if( m_socket.hasPendingDatagrams() )
    QMetaObject::invokeMethod( this, &NetworkBroadcaster::onReadyRead, Qt::QueuedConnection );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
QList<int> NetworkBroadcaster::listenToGroup( const QHostAddress& group, const QList<int>& interface_indexes )
{
  QList<int> failed;
  const QSet<int> wanted( interface_indexes.cbegin(), interface_indexes.cend() );
  const QSet<int> joined = m_groupInterfaces;
  for( const int index : joined )
  {
    if( wanted.contains( index ) && group == m_listenedGroup )
      continue;
    if( isActive() )
      m_socket.leaveMulticastGroup( m_listenedGroup, QNetworkInterface::interfaceFromIndex( index ) );
    m_groupInterfaces.remove( index );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "left multicast group" << qPrintable( m_listenedGroup.toString() ) << "on interface" << index;
  }
  m_listenedGroup = group;
  if( !isActive() || group.isNull() )
    return failed;
  for( const int index : wanted )
  {
    if( m_groupInterfaces.contains( index ) )
      continue;
    const QNetworkInterface network_interface = QNetworkInterface::interfaceFromIndex( index );
    if( !network_interface.isValid() || !m_socket.joinMulticastGroup( group, network_interface ) )
    {
      failed.append( index );
      continue;
    }
    m_groupInterfaces.insert( index );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "listens to multicast group" << qPrintable( group.toString() ) << "on"
                         << qPrintable( network_interface.name() ) << "-- nothing written to it";
  }
  return failed;
}

QList<int> NetworkBroadcaster::groupInterfaces() const
{
  QList<int> indexes( m_groupInterfaces.cbegin(), m_groupInterfaces.cend() );
  std::ranges::sort( indexes );
  return indexes;
}
#endif
