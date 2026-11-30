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


#include "PluginBridgeStreamConnection.h"
#include "Log.h"

#include <QLocalSocket>
#include <QTcpSocket>

PluginBridgeStreamConnection::PluginBridgeStreamConnection( QIODevice* socket, qint64 max_line_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent )
 : PluginBridgeConnection( max_line_bytes, max_buffered_bytes, auth_timeout_msecs, parent ),
   mp_socket( socket )
{
  setObjectName( QStringLiteral( "PluginBridgeStreamConnection" ) );
  mp_socket->setParent( this );
  connect( mp_socket, &QIODevice::readyRead, this, &PluginBridgeStreamConnection::onReadyRead );
  if( auto* local_socket = qobject_cast<QLocalSocket*>( mp_socket ) )
    connect( local_socket, &QLocalSocket::disconnected, this, &PluginBridgeStreamConnection::onCarrierGone );
  else if( auto* tcp_socket = qobject_cast<QTcpSocket*>( mp_socket ) )
    connect( tcp_socket, &QTcpSocket::disconnected, this, &PluginBridgeStreamConnection::onCarrierGone );
  connect( mp_socket, &QIODevice::bytesWritten, this, &PluginBridgeStreamConnection::onCarrierBytesWritten );
}

qint64 PluginBridgeStreamConnection::carrierBytesToWrite() const
{
  return mp_socket->bytesToWrite();
}

void PluginBridgeStreamConnection::carrierWrite( const QByteArray& message )
{
  mp_socket->write( message + '\n' );
}

bool PluginBridgeStreamConnection::carrierDisconnect()
{
  if( auto* local_socket = qobject_cast<QLocalSocket*>( mp_socket ) )
  {
    local_socket->disconnectFromServer();
    return local_socket->state() == QLocalSocket::UnconnectedState;
  }
  if( auto* tcp_socket = qobject_cast<QTcpSocket*>( mp_socket ) )
  {
    tcp_socket->disconnectFromHost();
    return tcp_socket->state() == QAbstractSocket::UnconnectedState;
  }
  mp_socket->close();
  return true;
}

void PluginBridgeStreamConnection::carrierAbort()
{
  if( auto* local_socket = qobject_cast<QLocalSocket*>( mp_socket ) )
    local_socket->abort();
  else if( auto* tcp_socket = qobject_cast<QTcpSocket*>( mp_socket ) )
    tcp_socket->abort();
  else
    mp_socket->close();
}

void PluginBridgeStreamConnection::onReadyRead()
{
  while( !isClosed() && mp_socket->canReadLine() )
  {
    QByteArray line = mp_socket->readLine( maxMessageBytes() + 2 ); // at most the bound plus its newline
    if( !line.endsWith( '\n' ) )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "app sent a line over" << maxMessageBytes() << "bytes -- closing the connection";
      abort();
      return;
    }
    line.chop( 1 );
    if( line.endsWith( '\r' ) )
      line.chop( 1 );
    receive( line ); // may close the connection, or unbind its endpoint
  }
  if( !isClosed() && mp_socket->bytesAvailable() > maxMessageBytes() )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "app sent a line over" << maxMessageBytes() << "bytes -- closing the connection";
    abort();
  }
}
