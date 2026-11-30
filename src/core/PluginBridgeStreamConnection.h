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


#ifndef MM_PLUGINBRIDGESTREAMCONNECTION_H
#define MM_PLUGINBRIDGESTREAMCONNECTION_H

#include "PluginBridgeConnection.h"

class QIODevice;

/**
 * @class PluginBridgeStreamConnection
 * @brief The plugin bridge over a byte stream: a `QLocalSocket` or a loopback `QTcpSocket`, one JSON object per `\n`-terminated line.
 */
class PluginBridgeStreamConnection : public PluginBridgeConnection
{
  Q_OBJECT
public:
  /**
   * @param socket The accepted socket, reparented to this connection.
   * @param max_line_bytes [Plugins] bridgeMaxLineBytes: a longer line from the app closes the connection.
   * @param max_buffered_bytes [Plugins] bridgeMaxBufferedBytes: the unread output data may fill.
   * @param auth_timeout_msecs Unauthenticated this long (milliseconds), closed.
   * @param parent The owner; null for a parentless connection.
   */
  PluginBridgeStreamConnection( QIODevice* socket, qint64 max_line_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent = nullptr );

protected:
  [[nodiscard]] qint64 carrierBytesToWrite() const override;
  void carrierWrite( const QByteArray& message ) override;
  bool carrierDisconnect() override;
  void carrierAbort() override;

private:
  void onReadyRead();

  QIODevice* mp_socket;
};

#endif // MM_PLUGINBRIDGESTREAMCONNECTION_H
