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


#include "UdpLiveChannelTransport.h"
#include "Log.h"

#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QUdpSocket>

UdpLiveChannelTransport::UdpLiveChannelTransport( QObject* parent )
 : QObject( parent ),
   mp_socket( new QUdpSocket( this ) )
{
  setObjectName( QStringLiteral( "UdpLiveChannelTransport" ) );
  connect( mp_socket, &QUdpSocket::readyRead, this, &UdpLiveChannelTransport::onReadyRead );
}

UdpLiveChannelTransport::~UdpLiveChannelTransport()
{
  close();
}

quint16 UdpLiveChannelTransport::bind( quint16 preferred_port )
{
  // DontShareAddress: on Windows the platform default shares the port (SO_REUSEADDR), and a second instance would bind the same port too
  // and steal half the datagrams; it must fail and take an ephemeral port instead.
  if( preferred_port != 0 && mp_socket->bind( QHostAddress::Any, preferred_port, QAbstractSocket::DontShareAddress ) )
    return mp_socket->localPort();
  if( preferred_port != 0 )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "cannot bind UDP port" << preferred_port << "(" << qPrintable( mp_socket->errorString() ) << ") -- taking an ephemeral one";
  if( mp_socket->bind( QHostAddress::Any, 0 ) )
    return mp_socket->localPort();
  qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot bind any UDP port:" << qPrintable( mp_socket->errorString() );
  return 0;
}

QList<NetworkAddress> UdpLiveChannelTransport::localEndpoints( int max_count ) const
{
  QList<NetworkAddress> endpoints;
  const quint16 port = mp_socket->localPort();
  if( port == 0 )
    return endpoints;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    const QNetworkInterface::InterfaceFlags flags = network_interface.flags();
    if( !flags.testFlag( QNetworkInterface::IsUp ) || !flags.testFlag( QNetworkInterface::IsRunning ) || flags.testFlag( QNetworkInterface::IsLoopBack ) )
      continue;
    for( const QNetworkAddressEntry& entry : network_interface.addressEntries() )
    {
      const QHostAddress address = entry.ip();
      if( address.isLoopback() || address.isLinkLocal() || address.isNull() )
        continue;
      if( endpoints.size() >= max_count )
        return endpoints;
      endpoints.append( NetworkAddress( address, port ) );
    }
  }
  return endpoints;
}

bool UdpLiveChannelTransport::send( const QByteArray& datagram, const NetworkAddress& to )
{
  return mp_socket->writeDatagram( datagram, to.hostAddress(), to.hostPort() ) == datagram.size();
}

void UdpLiveChannelTransport::setReceiver( Receiver receiver )
{
  m_receiver = std::move( receiver );
}

void UdpLiveChannelTransport::close()
{
  if( mp_socket->state() != QAbstractSocket::UnconnectedState )
    mp_socket->close();
}

void UdpLiveChannelTransport::onReadyRead()
{
  while( mp_socket->hasPendingDatagrams() )
  {
    const QNetworkDatagram datagram = mp_socket->receiveDatagram();
    if( !datagram.isValid() || !m_receiver )
      continue;
    // A v4 peer on the dual-stack socket arrives as ::ffff:a.b.c.d: back to v4, so that it compares with the endpoints the peer listed.
    QHostAddress sender = datagram.senderAddress();
    bool is_v4 = false;
    const quint32 v4 = sender.toIPv4Address( &is_v4 );
    if( is_v4 )
      sender = QHostAddress( v4 );
    m_receiver( datagram.data(), NetworkAddress( sender, static_cast<quint16>( datagram.senderPort() ) ) );
  }
}
