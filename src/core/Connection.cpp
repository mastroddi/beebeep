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

#include "Connection.h"
#include "LinkIdentityProof.h"
#include "LinkRetireProtocol.h"
#include "Log.h"

namespace
{

/**
 * How many messages Connection buffers while waiting for setReadyForUse().
 * Past this, the connection is closed instead of buffering further: normal
 * identification is near-instant (an in-process cross-thread round trip at
 * most), so a backlog this size means either a misbehaving peer or an
 * anomalously stuck identification, not legitimate traffic.
 */
constexpr int c_maxPendingMessagesBeforeReady = 64;

} // anonymous namespace

Connection::Connection( SecurityManager& security_manager, const LinkStaticKeyInterface& static_key, const QUuid& local_private_uuid,
                        const Config& config, quint16 local_listen_port, QObject* parent )
  : ConnectionSocket( security_manager, static_key, config, local_listen_port, parent )
  , m_localPrivateUuid( local_private_uuid )
{
  connect( this, &ConnectionSocket::messageReceived, this, &Connection::onMessageReceived );
  connect( this, &ConnectionSocket::unsupportedMessageTypeReceived, this, &Connection::onUnsupportedMessageTypeReceived );
  connect( this, &ConnectionSocket::handshakeCompleted, this, &Connection::onHandshakeCompleted );
  connect( this, &QAbstractSocket::connected, this, [ this ]() { m_reachedPeer = true; } );
  connect( this, &ConnectionSocket::byeReceived, this, [ this ]( LinkByeReason reason, const QString& )
  {
    m_byeReceived = true;
    m_byeReason = reason;
  } );
}

DialEndFacts Connection::dialEndFacts() const
{
  DialEndFacts facts;
  facts.reachedPeer = reachedPeer();
  facts.handshakeCompleted = isHandshakeCompleted();
  facts.receivedBye = m_byeReceived;
  facts.byeReason = m_byeReason;
  facts.sentByeReason = sentByeReason();
  facts.connectTimedOut = hasTimedOutConnecting();
  facts.handshakeTimedOut = hasTimedOutHandshaking();
  facts.socketError = firstSocketError();
  facts.keepaliveGaveUp = hasKeepaliveGivenUp();
  return facts;
}

bool Connection::sendMessage( const Message& message, std::optional<SmartSendClass::Class> send_class_hint )
{
  return sendData( message.toByteArray(), send_class_hint );
}

void Connection::setReadyForUse( VNumber user_id )
{
  m_userId = user_id;

  QList<Message> pending;
  pending.swap( m_pendingMessages );
  m_pendingBytes = 0;
  if( !pending.isEmpty() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( networkAddress().toString() )
                          << "ready for use; flushing" << pending.size() << "buffered message(s)";
  for( const Message& message : pending )
    deliverMessage( message );
}

void Connection::onMessageReceived( const Message& message )
{
  if( message.type() == Message::Type::Identity )
  {
    if( m_identityAnnounced )
      return; // A second announcement changes nothing; the peer does not get to re-identify mid-connection.

    // The peer's proof is made with its own role: the opposite of ours.
    const LinkIdentityProof::SenderRole peer_role = isServerSocket() ? LinkIdentityProof::SenderRole::Dialer : LinkIdentityProof::SenderRole::Acceptor;
    QUuid peer_uuid;
    if( !LinkIdentityProof::verify( message.data(), linkConfirmationKey(), peer_role, linkId(), peer_uuid ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( networkAddress().toString() )
                              << "sent an identity it could not prove (" << message.data().size() << "bytes)";
      sendBye( LinkByeReason::IdentityNotProven );
      return;
    }

    m_identityAnnounced = true;
    m_peerUuid = peer_uuid;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( networkAddress().toString() )
                          << "proved identity" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                          << "static key" << peerStaticKey().toHex().left( 16 ).constData();
    emit identityAnnounced( peer_uuid, peerStaticKey() );
    return;
  }

  if( isReadyForUse() )
  {
    deliverMessage( message );
    return;
  }

  if( m_pendingMessages.size() >= c_maxPendingMessagesBeforeReady )
  {
    sendBye( LinkByeReason::TooManyBeforeIdentity );
    return;
  }

  // **Bytes as well as messages**: a count alone let 64 frames of 8 MiB
  // wait here for a peer nobody knows yet.
  const qint64 message_bytes = message.toByteArray().size();
  if( m_pendingBytes + message_bytes > config().pendingBytesBeforeIdentityMax )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( networkAddress().toString() ) << "sent more than"
                            << config().pendingBytesBeforeIdentityMax << "bytes before its identity was confirmed -- closing the link";
    sendBye( LinkByeReason::TooMuchBeforeIdentity );
    return;
  }

  m_pendingBytes += message_bytes;
  m_pendingMessages.append( message );
}

void Connection::deliverMessage( const Message& message )
{
  if( !m_messageGate.admits( message ) )
  {
    if( m_messageGate.dropped() == 1 )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropping a second preferences exchange on the link from" << qPrintable( networkAddress().toString() )
                           << "-- one per link; later ones counted, not logged";
    return;
  }
  if( message.type() != Message::Type::LinkRetire && message.type() != Message::Type::LinkRetireAck )
  {
    emit newMessage( m_userId, message );
    return;
  }

  quint64 link_id = 0;
  if( !LinkRetireProtocol::unpackLinkId( message.data(), link_id ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a malformed link retire message from" << qPrintable( networkAddress().toString() );
    return;
  }

  if( message.type() == Message::Type::LinkRetire )
    emit linkRetireReceived( link_id );
  else
    emit linkRetireAckReceived( link_id );
}

void Connection::onUnsupportedMessageTypeReceived( qint32 raw_type_value )
{
  // Unlike a real application Message, this is a fire-and-forget
  // notification, not content worth preserving -- if the peer's identity
  // isn't confirmed yet (no userId() to attach), there is no reply to
  // build anyway, so it is simply dropped rather than buffered the way
  // m_pendingMessages buffers real messages above.
  if( !isReadyForUse() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( networkAddress().toString() )
                          << "sent an unrecognized message type" << raw_type_value << "before its identity was confirmed; ignoring";
    return;
  }

  emit newUnsupportedMessageType( m_userId, raw_type_value );
}

void Connection::onHandshakeCompleted()
{
  m_handshakeCompletedTimer.start();
  const LinkIdentityProof::SenderRole local_role = isServerSocket() ? LinkIdentityProof::SenderRole::Acceptor : LinkIdentityProof::SenderRole::Dialer;
  sendMessage( Message( Message::Type::Identity, LinkIdentityProof::pack( m_localPrivateUuid, linkConfirmationKey(), local_role, linkId() ) ) );
}

void Connection::onTickEvent()
{
  ConnectionSocket::onTickEvent();

  // Not on a link already closing: a lingering close still reads as handshaked, and its Bye was said.
  if( isHandshakeCompleted() && !isAborted() && !isReadyForUse() && m_handshakeCompletedTimer.isValid() &&
      m_handshakeCompletedTimer.elapsed() > config().maxMsecsWaitingForIdentity )
  {
    sendBye( LinkByeReason::IdentityTimeout );
  }
}
