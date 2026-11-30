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



#ifndef MM_PLUGINBRIDGEWEBSOCKETCONNECTION_H
#define MM_PLUGINBRIDGEWEBSOCKETCONNECTION_H

#include "PluginBridgeConnection.h"

class QWebSocket;

/**
 * @class PluginBridgeWebSocketConnection
 * @brief The plugin bridge over a WebSocket: a mini-app's page, one JSON object per text message.
 *
 * Upgraded by MiniAppServer on the bundle's own loopback port, then handed
 * to PluginBridgeServer like any other connection: the banner, `auth`, the
 * guard and every command are the bridge's own. The bound on one message
 * is the line bound (`[Plugins] bridgeMaxLineBytes`), given to the socket
 * itself, which closes a page that sends more; **a binary message is not a
 * bridge message** and cuts the page off.
 */
class PluginBridgeWebSocketConnection : public PluginBridgeConnection
{
  Q_OBJECT
public:
  /**
   * @param socket The upgraded socket, owned by this connection from now on.
   * @param max_message_bytes [Plugins] bridgeMaxLineBytes: a longer message from the page closes the connection.
   * @param max_buffered_bytes [Plugins] bridgeMaxBufferedBytes: the unread output data may fill.
   * @param auth_timeout_msecs Unauthenticated this long (milliseconds), closed.
   * @param parent The owner; null for a parentless connection.
   */
  PluginBridgeWebSocketConnection( QWebSocket* socket, qint64 max_message_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent = nullptr );

  /** @brief A page still connected is told "going away" and cut, so that its socket is freed -- see cutOff(). */
  ~PluginBridgeWebSocketConnection() override;

  /**
   * @brief Says "going away" to a page still connected, as QWebSocket's own destructor would, and cuts its socket at once.
   *
   * **Because a QWebSocket destroyed while connected leaks the QTcpSocket
   * under it** when the socket came from QAbstractHttpServer's upgrade
   * (measured on Qt 6.12, ~17 KiB per page): the HTTP server takes the
   * QTcpSocket off its QTcpServer, the QWebSocket never becomes its
   * parent, and only the HTTP server frees it, when it sees the socket
   * disconnect. Closed with the code the destructor would send, flushed
   * (the page is on loopback) and aborted, the page hears the same 1001
   * and the HTTP server sees the disconnection -- which is why both this
   * connection's destructor and MiniAppServer's call it: whichever of
   * the two goes first, the HTTP server is still there to see it.
   */
  static void cutOff( QWebSocket& socket );

protected:
  [[nodiscard]] qint64 carrierBytesToWrite() const override;
  void carrierWrite( const QByteArray& message ) override;
  bool carrierDisconnect() override;
  void carrierAbort() override;

private:
  QWebSocket* mp_socket;
};

#endif // MM_PLUGINBRIDGEWEBSOCKETCONNECTION_H
