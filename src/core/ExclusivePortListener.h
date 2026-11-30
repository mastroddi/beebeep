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

#ifndef MM_EXCLUSIVEPORTLISTENER_H
#define MM_EXCLUSIVEPORTLISTENER_H

#include <QHostAddress>
#include <QString>

class QTcpServer;

/**
 * @class ExclusivePortListener
 * @brief Makes a QTcpServer listen on a port only if no other socket holds it, one implementation file per platform, selected by CMake.
 *
 * A caller that falls back to another port when its first choice is taken
 * needs the bind to be refused while another program holds that port; this
 * class is where that promise is kept.
 *
 * - ExclusivePortListener_win.cpp -- Windows: **deliberately a native socket
 *   handed to QTcpServer::setSocketDescriptor()**. QTcpServer::listen() on
 *   QHostAddress::Any binds a dual-stack `[::]` socket, and Windows lets that
 *   bind succeed while a socket of another program holds `0.0.0.0` on the
 *   same port: two listeners on one port, an IPv4 connection reaching
 *   either. The native socket is bound with `SO_EXCLUSIVEADDRUSE`, which
 *   Windows refuses (`WSAEADDRINUSE`) against any holder of the port, plain
 *   or `SO_REUSEADDR`, IPv4 or IPv6, and which keeps any later bind of
 *   another socket to that port out while it listens.
 * - ExclusivePortListener_other.cpp -- every other platform:
 *   QTcpServer::listen() unchanged. Linux refuses that bind (`EADDRINUSE`)
 *   while another socket listens on the port, IPv4 holder included.
 */
class ExclusivePortListener
{
public:
  ExclusivePortListener() = delete;

  /**
   * @brief Starts server listening on address and port, refused if another socket holds the port.
   *
   * port 0 lets the system choose; server.serverPort() is then the port
   * really bound. server must not be listening yet; its
   * listenBacklogSize() is kept. On success server owns the socket and
   * closes it on QTcpServer::close() or its destruction, as after
   * QTcpServer::listen().
   *
   * @param server Not listening yet; owns the socket on success.
   * @param address The address to bind; QHostAddress::Any listens on every interface.
   * @param port The port to bind; 0 lets the system choose.
   * @param error_string When not null, receives a human-readable reason on failure.
   * @return true when server listens.
   */
  [[nodiscard]] static bool listen( QTcpServer& server, const QHostAddress& address, quint16 port, QString* error_string = nullptr );
};

#endif // MM_EXCLUSIVEPORTLISTENER_H
