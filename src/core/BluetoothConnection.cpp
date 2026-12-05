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

#include "BluetoothConnection.h"
#include "LinkIdentityProof.h"
#include "Log.h"

namespace
{

/**
 * How many messages BluetoothConnection buffers while waiting for
 * setReadyForUse() -- same value and rationale as Connection's own
 * c_maxPendingMessagesBeforeReady.
 */
constexpr int c_maxPendingMessagesBeforeReady = 64;

} // anonymous namespace

BluetoothConnection::BluetoothConnection( SecurityManager& security_manager, const LinkStaticKeyInterface& static_key, BluetoothLinkInterface& link,
                                          const QUuid& local_private_uuid, const Config& config, QObject* parent )
  : BluetoothConnectionSocket( security_manager, static_key, link, config, parent )
  , m_localPrivateUuid( local_private_uuid )
{
  connect( this, &BluetoothConnectionSocket::messageReceived, this, &BluetoothConnection::onMessageReceived );
  connect( this, &BluetoothConnectionSocket::unsupportedMessageTypeReceived, this, &BluetoothConnection::onUnsupportedMessageTypeReceived );
  connect( this, &BluetoothConnectionSocket::handshakeCompleted, this, &BluetoothConnection::onHandshakeCompleted );
}

bool BluetoothConnection::sendMessage( const Message& message )
{
  return sendData( message.toByteArray() );
}

void BluetoothConnection::setReadyForUse( VNumber user_id )
{
  m_userId = user_id;
}

void BluetoothConnection::deliverHeldMessages()
{
  if( !isReadyForUse() )
    return;

  QList<Message> pending;
  pending.swap( m_pendingMessages );
  m_pendingBytes = 0;
  if( !pending.isEmpty() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peer ready for use; flushing" << pending.size() << "buffered message(s)";
  for( const Message& message : pending )
    deliver( message );
}

void BluetoothConnection::deliver( const Message& message )
{
  if( !m_messageGate.admits( message ) )
  {
    if( m_messageGate.dropped() == 1 )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropping a second preferences exchange on a Bluetooth link -- one per link; later ones counted, not logged";
    return;
  }
  emit newMessage( m_userId, message );
}

void BluetoothConnection::onMessageReceived( const Message& message )
{
  if( message.type() == Message::Type::Identity )
  {
    if( m_identityAnnounced )
      return; // A second announcement changes nothing; the peer does not get to re-identify mid-connection.

    // The peer's proof is made with its own role: the opposite of ours. No link id over Bluetooth (LinkIdentityProof).
    const LinkIdentityProof::SenderRole peer_role = isServerSocket() ? LinkIdentityProof::SenderRole::Dialer : LinkIdentityProof::SenderRole::Acceptor;
    QUuid peer_uuid;
    if( !LinkIdentityProof::verify( message.data(), linkConfirmationKey(), peer_role, 0, peer_uuid ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peer sent an identity it could not prove (" << message.data().size() << "bytes)";
      sendBye( LinkByeReason::IdentityNotProven );
      return;
    }

    m_identityAnnounced = true;
    m_peerUuid = peer_uuid;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peer proved identity" << qPrintable( peer_uuid.toString( QUuid::WithoutBraces ) )
                          << "static key" << peerStaticKey().toHex().left( 16 ).constData();
    emit identityAnnounced( peer_uuid, peerStaticKey() );
    return;
  }

  if( isReadyForUse() && m_pendingMessages.isEmpty() )
  {
    deliver( message );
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
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peer sent more than"
                            << config().pendingBytesBeforeIdentityMax << "bytes before its identity was confirmed -- closing the link";
    sendBye( LinkByeReason::TooMuchBeforeIdentity );
    return;
  }

  m_pendingBytes += message_bytes;
  m_pendingMessages.append( message );
}

void BluetoothConnection::onUnsupportedMessageTypeReceived( qint32 raw_type_value )
{
  // Same reasoning as Connection::onUnsupportedMessageTypeReceived(): a
  // fire-and-forget notification, not content worth buffering the way
  // m_pendingMessages buffers real messages above.
  if( !isReadyForUse() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peer sent an unrecognized message type" << raw_type_value
                          << "before its identity was confirmed; ignoring";
    return;
  }

  emit newUnsupportedMessageType( m_userId, raw_type_value );
}

void BluetoothConnection::onHandshakeCompleted()
{
  m_handshakeCompletedTimer.start();
  if( !m_isIdentityWithheld )
    sendIdentity();
}

void BluetoothConnection::setIdentityWithheld( bool is_withheld ) noexcept
{
  m_isIdentityWithheld = is_withheld;
}

void BluetoothConnection::discloseIdentity()
{
  if( !m_isIdentityWithheld )
    return;
  m_isIdentityWithheld = false;
  if( isHandshakeCompleted() )
    sendIdentity();
}

void BluetoothConnection::sendIdentity()
{
  const LinkIdentityProof::SenderRole local_role = isServerSocket() ? LinkIdentityProof::SenderRole::Acceptor : LinkIdentityProof::SenderRole::Dialer;
  sendMessage( Message( Message::Type::Identity, LinkIdentityProof::pack( m_localPrivateUuid, linkConfirmationKey(), local_role, 0 ) ) );
}

void BluetoothConnection::onTickEvent()
{
  BluetoothConnectionSocket::onTickEvent();

  if( isHandshakeCompleted() && !isReadyForUse() && m_handshakeCompletedTimer.isValid() &&
      m_handshakeCompletedTimer.elapsed() > config().maxMsecsWaitingForIdentity )
  {
    sendBye( LinkByeReason::IdentityTimeout );
  }
}
