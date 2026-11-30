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


#include "PluginBridgeConnection.h"
#include "BridgeSessionEndpoint.h"
#include "Log.h"

#include <QJsonDocument>

PluginBridgeConnection::PluginBridgeConnection( qint64 max_message_bytes, qint64 max_buffered_bytes, int auth_timeout_msecs, QObject* parent )
 : QObject( parent ),
   m_maxMessageBytes( max_message_bytes ),
   m_maxBufferedBytes( max_buffered_bytes )
{
  setObjectName( QStringLiteral( "PluginBridgeConnection" ) );
  m_authTimer.setSingleShot( true );
  m_authTimer.setInterval( auth_timeout_msecs );
  connect( &m_authTimer, &QTimer::timeout, this, &PluginBridgeConnection::authTimedOut );
  m_authTimer.start();
  m_flushTimer.setSingleShot( true );
  m_flushTimer.setInterval( auth_timeout_msecs );
  connect( &m_flushTimer, &QTimer::timeout, this, &PluginBridgeConnection::abort ); // an app that never reads its last messages
}

BridgeSessionEndpoint* PluginBridgeConnection::endpoint() const noexcept
{
  return m_endpoint.data();
}

void PluginBridgeConnection::bindTo( const QUuid& session_id, BridgeSessionEndpoint* endpoint )
{
  Q_ASSERT( !isBound() );
  m_authTimer.stop();
  m_sessionId = session_id;
  m_endpoint = endpoint;
}

PluginBridgeConnection::WriteResult PluginBridgeConnection::tryWriteMessage( const QJsonObject& object )
{
  if( m_closed )
    return WriteResult::Closed;
  const QByteArray message = QJsonDocument( object ).toJson( QJsonDocument::Compact );
  if( message.size() > m_maxMessageBytes ) // the bound is the message's, its framing aside -- as for what the app sends
    return WriteResult::OverMessageBound;
  if( carrierBytesToWrite() + message.size() > m_maxBufferedBytes )
  {
    m_waitingForDrain = true;
    return WriteResult::Busy;
  }
  carrierWrite( message );
  return WriteResult::Written;
}

bool PluginBridgeConnection::writeMessage( const QJsonObject& object )
{
  if( m_closed )
    return false;
  const QByteArray message = QJsonDocument( object ).toJson( QJsonDocument::Compact );
  if( message.size() > m_maxMessageBytes )
    return false;
  // A reply or a state event is a few bytes: it may go past the bound that holds the data back, up to twice it -- beyond
  // that the app is too slow (the console's rule): closed, not fed without bound. For the bridge, the app is then gone.
  if( carrierBytesToWrite() + message.size() > 2 * m_maxBufferedBytes )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "app too slow to read its events -- closing the connection";
    close();
    return false;
  }
  carrierWrite( message );
  return true;
}

void PluginBridgeConnection::receive( const QByteArray& message )
{
  if( !m_closed )
    emit messageReceived( message );
}

void PluginBridgeConnection::onCarrierBytesWritten()
{
  if( m_waitingForDrain && !m_closed && carrierBytesToWrite() <= m_maxBufferedBytes / 2 )
  {
    m_waitingForDrain = false;
    emit drained();
  }
}

void PluginBridgeConnection::close()
{
  if( m_closed )
    return;
  m_closed = true;
  m_authTimer.stop();
  // Flushed first: the last event (ended, suspended) and a reply must reach the app before the end -- so closed() waits for the
  // carrier's own disconnect, which comes once what is left was written; deleting the carrier earlier would abort it.
  if( carrierDisconnect() )
    QMetaObject::invokeMethod( this, &PluginBridgeConnection::onCarrierGone, Qt::QueuedConnection ); // never inside the caller's own stack
  else
    m_flushTimer.start();
}

void PluginBridgeConnection::closeWith( const QString& reason )
{
  if( m_closed )
    return;
  m_closeReason = reason;
  close();
}

void PluginBridgeConnection::abort()
{
  m_closed = true;
  m_authTimer.stop();
  m_flushTimer.stop();
  carrierAbort();
  QMetaObject::invokeMethod( this, &PluginBridgeConnection::onCarrierGone, Qt::QueuedConnection );
}

void PluginBridgeConnection::onCarrierGone()
{
  if( m_closedEmitted )
    return;
  m_closedEmitted = true;
  m_closed = true;
  m_authTimer.stop();
  m_flushTimer.stop();
  emit closed();
}
