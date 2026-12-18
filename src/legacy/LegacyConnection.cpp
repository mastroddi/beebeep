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

#include "LegacyConnection.h"
#include "FileTransferControlPayload.h"
#include "FileTransferRequestPayload.h"
#include "LegacyCodec.h"
#include "LegacyDirectory.h"
#include "LegacyFileTransferServer.h"
#include "Log.h"
#include "LogText.h"

namespace
{

/** Same bound, and same reason, as Connection's own c_maxPendingMessagesBeforeReady. */
constexpr int c_maxPendingMessagesBeforeReady = 64;

} // anonymous namespace


LegacyConnection::LegacyConnection( const Config& config, const QUuid& default_group_uuid, LegacyDirectory& directory, LegacyFileTransferServer* file_transfer_server, QObject* parent )
 : LegacyConnectionSocket( config, parent ),
   m_defaultGroupUuid( default_group_uuid ),
   m_directory( directory ),
   mp_fileTransferServer( file_transfer_server )
{
  setObjectName( "LegacyConnection" );
  connect( this, &LegacyConnectionSocket::handshakeCompleted, this, &LegacyConnection::onPeerHelloAccepted );
  connect( this, &LegacyConnectionSocket::messageReceived, this, &LegacyConnection::onLegacyMessageReceived );
  connect( this, &LegacyConnectionSocket::pongReceived, this, &LegacyConnection::onPongReceived );
  connect( this, &QAbstractSocket::connected, this, [ this ]() { m_reachedPeer = true; } );
}

QUuid LegacyConnection::peerUuidFromHello( const LegacyHello& hello )
{
  return LegacyDirectory::userUuid( hello.accountName, hello.domainName, hello.userHash );
}

bool LegacyConnection::sendMessage( const Message& message )
{
  if( !mp_translator || !isHandshakeCompleted() )
    return false;

  if( mp_fileTransferServer )
  {
    bool ok = false;
    if( message.type() == Message::Type::FileTransferRequest )
    {
      const FileTransferRequestPayload request = FileTransferRequestPayload::fromByteArray( message.data(), &ok );
      if( ok && !mp_fileTransferServer->startDownload( request.messageId(), m_peerUuid, request.requestedOffset() ) )
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot start the legacy download of message" << qPrintable( request.messageId().toString( QUuid::WithoutBraces ) );
      return true;
    }

    if( message.type() == Message::Type::FileTransferControl )
    {
      const FileTransferControlPayload control = FileTransferControlPayload::fromByteArray( message.data(), &ok );
      if( !ok )
        return true;
      switch( control.action() )
      {
      case FileTransferControlPayload::Action::Pause:
        mp_fileTransferServer->pause( control.messageId(), m_peerUuid );
        return true;
      case FileTransferControlPayload::Action::Cancel:
      case FileTransferControlPayload::Action::Unavailable: // the old client has no such word: our file cannot be sent, the upload ends as a cancel
        mp_fileTransferServer->cancel( control.messageId(), m_peerUuid );
        return true;
      case FileTransferControlPayload::Action::Resume:
        return true; // a fresh FileTransferRequest follows, see FileTransferControlPayload::Action
      case FileTransferControlPayload::Action::Reject:
        deliver( mp_translator->fromCore( message ) ); // the old Refused, built from the offer before it is forgotten
        mp_fileTransferServer->forget( control.messageId(), m_peerUuid, FileTransferRecord::Direction::Receive );
        return true;
      case FileTransferControlPayload::Action::NumActions:
        return true;
      }
    }
  }

  deliver( mp_translator->fromCore( message ) );
  return true;
}

void LegacyConnection::setReadyForUse( VNumber user_id )
{
  m_userId = user_id;

  QList<Message> pending;
  pending.swap( m_pendingMessages );
  for( const Message& message : pending )
    emit newMessage( m_userId, message );
}

void LegacyConnection::onTickEvent()
{
  LegacyConnectionSocket::onTickEvent();

  if( isHandshakeCompleted() && !isReadyForUse() && m_handshakeCompletedTimer.isValid() &&
      m_handshakeCompletedTimer.elapsed() > config().maxMsecsWaitingForIdentity )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "identity of legacy peer" << qPrintable( networkAddress().toString() )
                         << "was not confirmed in time";
    m_handshakeCompletedTimer.invalidate();
    emit abortRequest();
  }
}

void LegacyConnection::onPeerHelloAccepted( const LegacyHello& peer_hello )
{
  // **A uuid-shaped hash is refused**: it always names a new-generation
  // user (no 5.x client has one of its own), and a 5.x HELLO carries no key
  // that could prove it. That user speaks the native protocol.
  if( !LegacyDirectory::uuidFromHash( peer_hello.userHash ).isNull() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "legacy peer" << qPrintable( networkAddress().toString() )
                           << "presents a new-generation identity in a BeeBEEP 5 HELLO, which proves nothing -- refused";
    emit abortRequest();
    return;
  }

  m_peerUuid = peerUuidFromHello( peer_hello );
  if( m_peerUuid.isNull() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "legacy peer" << qPrintable( networkAddress().toString() )
                           << "sent neither an account nor a user hash; no identity to give it";
    emit abortRequest();
    return;
  }

  if( mp_fileTransferServer )
    mp_fileTransferServer->setPeerPreNative( m_peerUuid, isPeerPreNative() );
  mp_translator = std::make_unique<LegacyProtocolTranslator>( m_peerUuid, config().localUuid, config().localHello, m_defaultGroupUuid, m_directory, mp_fileTransferServer );
  m_handshakeCompletedTimer.start();

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy peer" << qPrintable( LogText::quoted( peer_hello.nickname ) )
                       << "at" << qPrintable( networkAddress().toString() )
                       << "is" << qPrintable( m_peerUuid.toString( QUuid::WithoutBraces ) );

  deliver( mp_translator->onHandshakeCompleted( peer_hello ) );
  emit identityAnnounced( m_peerUuid );
}

void LegacyConnection::onLegacyMessageReceived( const LegacyMessage& message )
{
  if( mp_translator )
    deliver( mp_translator->fromPeer( message ) );
}

void LegacyConnection::onPongReceived()
{
  while( !m_awaitingPong.isEmpty() && m_awaitingPong.constFirst().first <= pongsReceived() )
  {
    const QList<quint64> legacy_ids = m_awaitingPong.takeFirst().second;
    if( mp_translator )
      deliver( mp_translator->deliveredWithoutReceipt( legacy_ids ) );
  }
}

void LegacyConnection::deliver( const LegacyProtocolTranslator::Output& output )
{
  const bool peer_sends_receipts = peerHello().protocolVersion >= LegacyCodec::c_receivedProtocolVersion;
  QList<quint64> written_chat_ids;
  for( const LegacyMessage& legacy_message : output.toPeer )
  {
    // The one door to the peer: nothing its protocol lacks, which an old client answers by closing the link.
    if( !LegacyCodec::isKnownToProtocol( legacy_message.type, peerHello().protocolVersion ) )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not sending" << qPrintable( LegacyCodec::headerForType( legacy_message.type ) )
                           << "to legacy peer" << qPrintable( networkAddress().toString() ) << "-- unknown to its protocol" << peerHello().protocolVersion;
      continue;
    }
    if( !LegacyConnectionSocket::sendMessage( legacy_message ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send" << qPrintable( LegacyCodec::headerForType( legacy_message.type ) )
                             << "to legacy peer" << qPrintable( networkAddress().toString() );
    else if( !peer_sends_receipts && legacy_message.type == LegacyMessage::Type::Chat )
      written_chat_ids.append( legacy_message.id );
  }

  // A peer without BEE-RECV: the answer to a PING written after the lines is the proof it read them.
  if( !written_chat_ids.isEmpty() )
  {
    if( const quint64 ping_number = sendNumberedPing(); ping_number > 0 )
      m_awaitingPong.append( { ping_number, written_chat_ids } );
  }

  if( mp_fileTransferServer )
  {
    // Registered before Core hears of the offer, so its request finds it.
    for( const LegacyProtocolTranslator::Output::IncomingFileOffer& offer : output.incomingFileOffers )
      (void)mp_fileTransferServer->registerIncomingOffer( offer.messageId, m_peerUuid, networkAddress().hostAddress(), offer.info );
    for( const QUuid& message_id : output.refusedOutgoingOffers )
      mp_fileTransferServer->forget( message_id, m_peerUuid, FileTransferRecord::Direction::Send );
  }

  for( const Message& message : output.toCore )
  {
    if( isReadyForUse() )
    {
      emit newMessage( m_userId, message );
      continue;
    }

    if( m_pendingMessages.size() >= c_maxPendingMessagesBeforeReady )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "too many messages from legacy peer" << qPrintable( networkAddress().toString() )
                             << "before its identity was confirmed";
      emit abortRequest();
      return;
    }
    m_pendingMessages.append( message );
  }
}
