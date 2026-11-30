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



#include "PluginBridgeWebSocketConnection.h"
#include "Log.h"

#include <QWebSocket>

PluginBridgeWebSocketConnection::PluginBridgeWebSocketConnection( QWebSocket* socket, qint64 max_message_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent )
 : PluginBridgeConnection( max_message_bytes, max_buffered_bytes, auth_timeout_msecs, parent ),
   mp_socket( socket )
{
  setObjectName( QStringLiteral( "PluginBridgeWebSocketConnection" ) );
  mp_socket->setParent( this );
  mp_socket->setMaxAllowedIncomingMessageSize( static_cast<quint64>( max_message_bytes ) );
  mp_socket->setMaxAllowedIncomingFrameSize( static_cast<quint64>( max_message_bytes ) );
  connect( mp_socket, &QWebSocket::textMessageReceived, this, [ this ]( const QString& message ) { receive( message.toUtf8() ); } );
  connect( mp_socket, &QWebSocket::binaryMessageReceived, this, [ this ]( const QByteArray& )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "page sent a binary message -- not a bridge message, closing the connection";
    abort();
  } );
  connect( mp_socket, &QWebSocket::disconnected, this, &PluginBridgeWebSocketConnection::onCarrierGone );
  connect( mp_socket, &QWebSocket::bytesWritten, this, &PluginBridgeWebSocketConnection::onCarrierBytesWritten );
}

PluginBridgeWebSocketConnection::~PluginBridgeWebSocketConnection()
{
  // Nothing of this half-destroyed connection may hear the disconnection.
  mp_socket->disconnect( this );
  cutOff( *mp_socket );
}

void PluginBridgeWebSocketConnection::cutOff( QWebSocket& socket )
{
  if( socket.state() == QAbstractSocket::UnconnectedState )
    return;
  socket.close( QWebSocketProtocol::CloseCodeGoingAway );
  socket.flush();
  socket.abort();
}

qint64 PluginBridgeWebSocketConnection::carrierBytesToWrite() const
{
  return mp_socket->bytesToWrite();
}

void PluginBridgeWebSocketConnection::carrierWrite( const QByteArray& message )
{
  mp_socket->sendTextMessage( QString::fromUtf8( message ) );
}

bool PluginBridgeWebSocketConnection::carrierDisconnect()
{
  if( mp_socket->state() == QAbstractSocket::UnconnectedState )
    return true;
  mp_socket->close( QWebSocketProtocol::CloseCodeNormal, closeReason() );
  return mp_socket->state() == QAbstractSocket::UnconnectedState;
}

void PluginBridgeWebSocketConnection::carrierAbort()
{
  mp_socket->abort();
}
