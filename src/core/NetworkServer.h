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

#ifndef MM_NETWORKSERVER_H
#define MM_NETWORKSERVER_H

#include <QTcpServer>

/**
 * @class NetworkServer
 * @brief Listens for inbound connections and hands off their raw socket descriptor.
 *
 * Overrides QTcpServer::incomingConnection() to grab the native socket
 * descriptor of an accepted connection directly, instead of letting QTcpServer
 * wrap it in a QTcpSocket first (which ConnectionSocket does not need and
 * would just have to be discarded). The descriptor is handed to whichever
 * thread will own the resulting ConnectionSocket via incomingSocketDescriptor(),
 * exactly the way ConnectionSocket::initSocket() expects it.
 *
 * Deliberately minimal: this class only listens and hands off descriptors.
 * Port selection policy (preferred port, fallback to another, fallback to
 * any available port) belongs to whatever owns it, not to NetworkServer
 * itself.
 */
class NetworkServer : public QTcpServer
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the server; listen() must still be called to actually bind and accept connections.
   * @param parent Optional QObject parent.
   */
  explicit NetworkServer( QObject* parent = Q_NULLPTR );

signals:
  /**
   * @brief Emitted for every inbound connection accepted by this server.
   * @param socket_descriptor Native socket descriptor, ready for ConnectionSocket::initSocket().
   */
  void incomingSocketDescriptor( qintptr socket_descriptor );

protected:
  /**
   * @brief Reimplemented from QTcpServer to forward the raw descriptor instead of wrapping it.
   * @param socket_descriptor Native socket descriptor of the accepted connection.
   */
  void incomingConnection( qintptr socket_descriptor ) override;
};

#endif // MM_NETWORKSERVER_H
