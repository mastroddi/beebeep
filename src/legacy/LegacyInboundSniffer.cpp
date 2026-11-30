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

#include "LegacyInboundSniffer.h"
#include "LegacyConnectionSocket.h"
#include "Log.h"

#include <QList>

#include <algorithm>

#ifdef Q_OS_WIN
  #include <winsock2.h>
  #include <ws2tcpip.h>
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/ioctl.h>
  #include <sys/socket.h>
  #include <unistd.h>
#endif

void LegacyInboundSniffer::closeDescriptor( qintptr socket_descriptor ) noexcept
{
#ifdef Q_OS_WIN
  ::closesocket( static_cast<SOCKET>( socket_descriptor ) );
#else
  ::close( static_cast<int>( socket_descriptor ) );
#endif
}

QPair<QHostAddress, quint16> LegacyInboundSniffer::peerAddressOf( qintptr socket_descriptor )
{
  sockaddr_storage storage{};
#ifdef Q_OS_WIN
  int length = static_cast<int>( sizeof( storage ) );
  if( ::getpeername( static_cast<SOCKET>( socket_descriptor ), reinterpret_cast<sockaddr*>( &storage ), &length ) != 0 )
    return {};
#else
  socklen_t length = sizeof( storage );
  if( ::getpeername( static_cast<int>( socket_descriptor ), reinterpret_cast<sockaddr*>( &storage ), &length ) != 0 )
    return {};
#endif
  const QHostAddress host( reinterpret_cast<const sockaddr*>( &storage ) );
  quint16 port = 0;
  if( storage.ss_family == AF_INET )
    port = ntohs( reinterpret_cast<const sockaddr_in*>( &storage )->sin_port );
  else if( storage.ss_family == AF_INET6 )
    port = ntohs( reinterpret_cast<const sockaddr_in6*>( &storage )->sin6_port );
  return { host, port };
}

int LegacyInboundSniffer::pendingFrom( const QHostAddress& peer_host ) const
{
  return static_cast<int>( std::ranges::count_if( m_pending, [ &peer_host ]( const Pending& pending ) { return pending.peerHost == peer_host; } ) );
}


LegacyInboundSniffer::LegacyInboundSniffer( QObject* parent )
 : QObject( parent )
{
  setObjectName( "LegacyInboundSniffer" );
  m_pollTimer.setParent( this );
  m_pollTimer.setInterval( c_pollIntervalMsecs );
  connect( &m_pollTimer, &QTimer::timeout, this, &LegacyInboundSniffer::onPollTimeout );
}

LegacyInboundSniffer::~LegacyInboundSniffer()
{
  cancelAll();
}

QByteArray LegacyInboundSniffer::peekAvailable( qintptr socket_descriptor, int max_bytes )
{
#ifdef Q_OS_WIN
  u_long available = 0;
  if( ::ioctlsocket( static_cast<SOCKET>( socket_descriptor ), FIONREAD, &available ) != 0 || available == 0 )
    return QByteArray();
  QByteArray bytes( static_cast<int>( qMin<u_long>( available, static_cast<u_long>( max_bytes ) ) ), Qt::Uninitialized );
  const int received = ::recv( static_cast<SOCKET>( socket_descriptor ), bytes.data(), static_cast<int>( bytes.size() ), MSG_PEEK );
#else
  int available = 0;
  if( ::ioctl( static_cast<int>( socket_descriptor ), FIONREAD, &available ) != 0 || available <= 0 )
    return QByteArray();
  QByteArray bytes( qMin( available, max_bytes ), Qt::Uninitialized );
  const auto received = ::recv( static_cast<int>( socket_descriptor ), bytes.data(), static_cast<size_t>( bytes.size() ), MSG_PEEK );
#endif
  if( received <= 0 )
    return QByteArray();
  bytes.truncate( static_cast<qsizetype>( received ) );
  return bytes;
}

void LegacyInboundSniffer::classify( qintptr socket_descriptor, const QHostAddress& peer_host )
{
  QElapsedTimer waiting_since;
  waiting_since.start();
  if( evaluate( socket_descriptor, waiting_since ) )
    return;

  m_pending.insert( socket_descriptor, Pending{ waiting_since, peer_host } );
  if( !m_pollTimer.isActive() )
    m_pollTimer.start();
}

void LegacyInboundSniffer::cancelAll()
{
  m_pollTimer.stop();
  const QList<qintptr> descriptors = m_pending.keys();
  m_pending.clear();
  for( const qintptr socket_descriptor : descriptors )
    closeDescriptor( socket_descriptor );
}

void LegacyInboundSniffer::onPollTimeout()
{
  // Snapshot first: classified() may lead the receiver to call classify()
  // again for a brand-new descriptor while this loop runs.
  const QList<qintptr> descriptors = m_pending.keys();
  for( const qintptr socket_descriptor : descriptors )
  {
    const auto it = m_pending.constFind( socket_descriptor );
    if( it == m_pending.constEnd() )
      continue;

    const Pending pending = it.value();
    m_pending.remove( socket_descriptor );
    if( !evaluate( socket_descriptor, pending.waitingSince ) )
      m_pending.insert( socket_descriptor, pending );
  }

  if( m_pending.isEmpty() )
    m_pollTimer.stop();
}

bool LegacyInboundSniffer::evaluate( qintptr socket_descriptor, const QElapsedTimer& waiting_since )
{
  const QByteArray head = peekAvailable( socket_descriptor, LegacyConnectionSocket::c_sniffBytes );
  LegacyConnectionSocket::SniffResult result = LegacyConnectionSocket::sniffInboundHandshake( head );

  if( result == LegacyConnectionSocket::SniffResult::NeedMoreBytes )
  {
    if( waiting_since.elapsed() < m_timeoutMsecs )
      return false;

    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "saw" << head.size() << "byte(s) in" << m_timeoutMsecs
                         << "ms from an inbound connection; handing it to the native path";
    result = LegacyConnectionSocket::SniffResult::NotLegacy;
  }

  emit classified( socket_descriptor, result == LegacyConnectionSocket::SniffResult::Legacy );
  return true;
}
