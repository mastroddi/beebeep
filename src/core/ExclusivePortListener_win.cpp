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

#include "ExclusivePortListener.h"

#include <QNetworkInterface>
#include <QTcpServer>

#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstring>
#include <system_error>

namespace
{
/** @return "<step> failed: <Windows' own text> (<code>)", for error_string. */
QString winsockFailure( const char* step, int error_code )
{
  return QStringLiteral( "%1 failed: %2 (%3)" )
    .arg( QLatin1StringView( step ), QString::fromStdString( std::system_category().message( error_code ) ).trimmed() )
    .arg( error_code );
}
} // namespace

bool ExclusivePortListener::listen( QTcpServer& server, const QHostAddress& address, quint16 port, QString* error_string )
{
  auto refuse = [error_string]( const QString& reason )
  {
    if( error_string )
      *error_string = reason;
    return false;
  };

  if( server.isListening() )
    return refuse( QStringLiteral( "the server is already listening" ) );

  // QHostAddress::Any is the dual-stack wildcard, as QTcpServer::listen()
  // binds it: one IPv6 socket that also takes IPv4 (IPV6_V6ONLY off).
  sockaddr_storage socket_address = {};
  int socket_address_size = 0;
  bool dual_stack = false;
  if( address == QHostAddress::Any || address.protocol() == QAbstractSocket::IPv6Protocol )
  {
    sockaddr_in6* ipv6 = reinterpret_cast<sockaddr_in6*>( &socket_address );
    ipv6->sin6_family = AF_INET6;
    ipv6->sin6_port = ::htons( port );
    dual_stack = address == QHostAddress::Any;
    if( !dual_stack )
    {
      const Q_IPV6ADDR bytes = address.toIPv6Address();
      std::memcpy( &ipv6->sin6_addr, bytes.c, sizeof( bytes.c ) );
      if( !address.scopeId().isEmpty() )
        ipv6->sin6_scope_id = static_cast<ULONG>( QNetworkInterface::interfaceIndexFromName( address.scopeId() ) );
    }
    socket_address_size = sizeof( sockaddr_in6 );
  }
  else if( address.protocol() == QAbstractSocket::IPv4Protocol )
  {
    sockaddr_in* ipv4 = reinterpret_cast<sockaddr_in*>( &socket_address );
    ipv4->sin_family = AF_INET;
    ipv4->sin_port = ::htons( port );
    ipv4->sin_addr.s_addr = ::htonl( address.toIPv4Address() );
    socket_address_size = sizeof( sockaddr_in );
  }
  else
  {
    return refuse( QStringLiteral( "cannot listen on the address \"%1\"" ).arg( address.toString() ) );
  }

  // Winsock counts its users: this one covers the socket until the server's
  // own engine, which holds Winsock for as long as it lives, has taken it.
  WSADATA wsa_data = {};
  const int startup_error = ::WSAStartup( MAKEWORD( 2, 2 ), &wsa_data );
  if( startup_error != 0 )
    return refuse( winsockFailure( "WSAStartup", startup_error ) );

  // Created as Qt creates its own: overlapped, and never inherited by a
  // child process, which would otherwise keep the port held after we close it.
  const SOCKET native_socket = ::WSASocketW( socket_address.ss_family, SOCK_STREAM, IPPROTO_TCP, nullptr, 0,
                                             WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT );
  auto fail = [&]( const char* step )
  {
    const int error_code = ::WSAGetLastError();
    if( native_socket != INVALID_SOCKET )
      ::closesocket( native_socket );
    ::WSACleanup();
    return refuse( winsockFailure( step, error_code ) );
  };
  if( native_socket == INVALID_SOCKET )
    return fail( "socket" );

  const BOOL exclusive = TRUE;
  if( ::setsockopt( native_socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>( &exclusive ), sizeof( exclusive ) ) != 0 )
    return fail( "SO_EXCLUSIVEADDRUSE" );
  if( socket_address.ss_family == AF_INET6 )
  {
    const DWORD ipv6_only = dual_stack ? 0 : 1;
    if( ::setsockopt( native_socket, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>( &ipv6_only ), sizeof( ipv6_only ) ) != 0 )
      return fail( "IPV6_V6ONLY" );
  }
  if( ::bind( native_socket, reinterpret_cast<const sockaddr*>( &socket_address ), socket_address_size ) != 0 )
    return fail( "bind" );
  if( ::listen( native_socket, server.listenBacklogSize() ) != 0 )
    return fail( "listen" );

  if( !server.setSocketDescriptor( static_cast<qintptr>( native_socket ) ) )
  {
    // **Deliberately closed only while the handle still looks like our
    // listener**: QTcpServer closes the descriptor itself on some of its own
    // failures, and a second closesocket() would close whatever socket
    // reused the handle meanwhile. A reused handle passes only if it is of
    // the same family and, when a port was asked, bound to that very port.
    const QString reason = server.errorString();
    sockaddr_storage bound_address = {};
    int bound_address_size = sizeof( bound_address );
    bool is_still_ours = ::getsockname( native_socket, reinterpret_cast<sockaddr*>( &bound_address ), &bound_address_size ) == 0
                         && bound_address.ss_family == socket_address.ss_family;
    if( is_still_ours && port != 0 )
    {
      const u_short bound_port = bound_address.ss_family == AF_INET6 ? reinterpret_cast<const sockaddr_in6*>( &bound_address )->sin6_port
                                                                     : reinterpret_cast<const sockaddr_in*>( &bound_address )->sin_port;
      is_still_ours = ::ntohs( bound_port ) == port;
    }
    if( is_still_ours )
      ::closesocket( native_socket );
    ::WSACleanup();
    return refuse( reason );
  }
  ::WSACleanup();
  return true;
}
