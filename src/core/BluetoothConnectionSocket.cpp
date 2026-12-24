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

#include "BluetoothConnectionSocket.h"
#include "FrameLimits.h"
#include "SecretBytes.h"
#include "LinkConfirmationKey.h"
#include "BluetoothHelloPayload.h"
#include "HelloPayload.h"
#include "LinkStaticKeyInterface.h"
#include "LinkEncryptionRule.h"
#include "Log.h"
#include "SecurityManager.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

namespace
{

/**
 * Upper bound on frames drained from the buffer in one feedIncomingChunk()
 * call, mirroring ConnectionSocket's own c_maxFramesPerReadyRead -- a peer
 * pipelining many small frames into one burst of chunks could otherwise
 * keep this loop running for as long as buffered data lasts. Past this
 * many frames, the rest is picked up on a fresh event loop iteration
 * instead (see drainBuffered()).
 */
constexpr int c_maxFramesPerFeed = 64;

/**
 * Bytes at the start of every chunk: its sequence number, one byte that
 * counts the chunks of one direction from 0 at the link's first and wraps
 * past 255. A chunk lost on the air shows at the next one to arrive.
 */
constexpr int c_chunkSequenceBytes = 1;

/** Control and Media bytes waiting for a link, at most: one more and its peer does not read. Far over what a Bluetooth link carries in a minute. */
constexpr qint64 c_maxQueuedBytes = 8 * 1024 * 1024;

/** The prologue's label, with its NUL: the whole Bluetooth handshake's version. */
constexpr char c_prologueLabel[] = "beebeep-bt-hello-v1";

/** The Identity proof key's label, with its NUL. */
constexpr char c_confirmationLabel[] = "beebeep-bt-confirm-v1";

} // anonymous namespace

BluetoothConnectionSocket::BluetoothConnectionSocket( SecurityManager& security_manager, const LinkStaticKeyInterface& static_key,
                                                      BluetoothLinkInterface& link, const Config& config, QObject* parent )
  : QObject( parent )
  , m_securityManager( security_manager )
  , m_staticKey( static_key )
  , m_link( link )
  , m_config( config )
{
  setObjectName( "BluetoothConnectionSocket" );
}

void BluetoothConnectionSocket::startHandshake()
{
  m_isDialer = true;
  // IK when we know whom we dial: nothing of ours, nor theirs, in clear, and nothing answered by another key.
  const bool knows_peer = m_config.peerStaticKey.size() == NoiseHandshake::c_keySize;
  const NoisePattern pattern = knows_peer ? NoisePattern::IK : NoisePattern::XX;
  mp_handshake = std::make_unique<NoiseHandshake>( pattern, true, prologue( pattern ), m_staticKey, knows_peer ? m_config.peerStaticKey : QByteArray() );
  HelloIntent intent = localIntent( LinkEncryptionRule::effective( m_config.encryptionPolicy ), m_config.compressionPolicy );
  intent.runId = m_config.runId;
  // XX's first message is in clear: its payload stays empty, the intent goes in message 3.
  const quint64 stamp = pattern == NoisePattern::IK && m_config.nextHelloStamp ? m_config.nextHelloStamp() : 0;
  if( sendHandshakeMessage( pattern == NoisePattern::IK ? BluetoothHelloPayload( intent, stamp ).toByteArray() : QByteArray() ) )
    m_isHelloSent = true;
}

bool BluetoothConnectionSocket::sendFrame( const QByteArray& payload )
{
  if( payload.size() > ( m_isHandshakeCompleted ? FrameLimits::c_maxFrameBytes : FrameLimits::c_maxHandshakeFrameBytes ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing to send a frame of" << payload.size() << "bytes over this Bluetooth link -- over FrameLimits";
    return false;
  }

  QByteArray block;
  QDataStream stream( &block, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << payload;

  // The number goes inside the write: a chunk is never longer than the link carries.
  const int data_per_chunk = std::max( 1, m_config.maxChunkSize - c_chunkSequenceBytes );
  for( qsizetype offset = 0; offset < block.size(); offset += data_per_chunk )
  {
    QByteArray chunk;
    chunk.reserve( c_chunkSequenceBytes + data_per_chunk );
    chunk.append( static_cast<char>( m_nextOutgoingSequence ) );
    chunk.append( QByteArrayView( block ).sliced( offset, std::min<qsizetype>( data_per_chunk, block.size() - offset ) ) );
    ++m_nextOutgoingSequence; // a refused write is a gap too: the peer's next chunk shows it
    if( !m_link.writeChunk( chunk ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "I/O error writing a chunk to the Bluetooth link";
      return false;
    }
    ++m_chunksWritten;
  }

  return true;
}

void BluetoothConnectionSocket::raiseMaxChunkSize( int chunk_size ) noexcept
{
  m_config.maxChunkSize = std::max( m_config.maxChunkSize, chunk_size );
}

QByteArray BluetoothConnectionSocket::prologue( NoisePattern pattern ) const
{
  QByteArray bytes( c_prologueLabel, static_cast<qsizetype>( sizeof( c_prologueLabel ) ) );
  bytes.append( static_cast<char>( pattern ) );
  return bytes;
}

QByteArray BluetoothConnectionSocket::headerOf( const QByteArray& frame, const QByteArray& data )
{
  return frame.left( frame.size() - data.size() );
}

bool BluetoothConnectionSocket::sendHandshakeMessage( const QByteArray& payload )
{
  if( !mp_handshake )
    return false;
  HandshakeFrame handshake_frame;
  handshake_frame.pattern = mp_handshake->pattern();
  handshake_frame.messageIndex = mp_handshake->nextMessageIndex();
  // The Message frame's own bytes before its data, hashed before the Noise message as the reader will: no data, so
  // the header of a Hello whose data comes next. Checked against the frame really written.
  const QByteArray header = Message( Message::Type::Hello, QByteArray() ).toByteArray();
  mp_handshake->mixHash( header );
  handshake_frame.noiseMessage = mp_handshake->writeMessage( payload );
  const QByteArray data = handshake_frame.noiseMessage.isEmpty() ? QByteArray() : handshake_frame.toByteArray();
  const QByteArray hello_frame = Message( Message::Type::Hello, data ).toByteArray();
  if( data.isEmpty() || headerOf( hello_frame, data ) != header )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to write a handshake message for this Bluetooth link";
    emit abortRequest();
    return false;
  }

  QByteArray frame;
  if( m_config.helloSeal.isValid() )
  {
    frame = m_config.helloSeal.seal( localSealRole(), hello_frame );
    if( frame.isEmpty() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal a handshake message for this Bluetooth link";
      emit abortRequest();
      return false;
    }
  }
  else if( m_config.requiresHelloSeal() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "has a network password but no key for it -- refusing to send a handshake message over this Bluetooth link in clear";
    emit abortRequest();
    return false;
  }
  else
  {
    frame = hello_frame;
  }

  if( !sendFrame( frame ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send a handshake message over this Bluetooth link";
    emit abortRequest();
    return false;
  }
  return true;
}

void BluetoothConnectionSocket::scheduleClose()
{
  // No deferral needed here, unlike ConnectionSocket::scheduleClose():
  // that one defers because closeConnection() calls flushAll(), which
  // re-enters onReadyRead() while it may still be iterating its own
  // QDataStream transaction. abortConnection() here only resets local
  // state -- it never re-enters drainBuffered() -- so calling it
  // synchronously is safe even from inside handleFrame().
  abortConnection();
}

void BluetoothConnectionSocket::abortConnection()
{
  m_isAborted = true;
  mp_handshake.reset();
  SecretBytes::wipe( m_linkConfirmationKey );
  m_linkConfirmationKey.clear();
  m_frameSeal.stop();
  m_sendQueue.clear();
  m_isHandshakeCompleted = false;
}

void BluetoothConnectionSocket::sendBye( LinkByeReason reason, const QString& text )
{
  Message bye( Message::Type::Bye );
  bye.setData( packLinkBye( reason, text ) );

  QByteArray payload = bye.toByteArray();

  if( m_isHandshakeCompleted )
  {
    payload = m_frameSeal.seal( payload );
    if( payload.isNull() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal BYE for this Bluetooth link";
      scheduleClose();
      return;
    }
  }
  else if( m_config.helloSeal.isValid() && !m_isPeerSealOpened )
  {
    // Sealed only for a peer that showed the password, as on TCP
    // (ConnectionSocket::sendBye()): a sealed Bye to anybody would be a
    // frame to test password guesses against.
    payload = reason == LinkByeReason::HelloSealNewer ? HelloSeal::versionNotice() : HelloSeal::decoy( payload.size() );
  }
  else if( m_config.helloSeal.isValid() )
  {
    payload = m_config.helloSeal.seal( localSealRole(), payload );
    if( payload.isEmpty() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal BYE for this Bluetooth link";
      scheduleClose();
      return;
    }
  }
  else if( m_config.requiresHelloSeal() )
  {
    // No key for the password: the Bye is not sent in clear either.
    scheduleClose();
    return;
  }

  sendFrame( payload );
  scheduleClose();
}

void BluetoothConnectionSocket::feedIncomingChunk( const QByteArray& chunk )
{
  if( m_isAborted )
    return;

  if( chunk.size() < c_chunkSequenceBytes )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "ignoring an empty chunk from this Bluetooth link";
    return;
  }

  ++m_chunksReceived;
  m_lastChunkTimer.start();
  m_keepaliveClock.noteRead();
  if( m_keepaliveClock.takeRespondingAgainTransition() )
    emit peerRespondingAgain();

  const quint8 sequence = static_cast<quint8>( chunk.at( 0 ) );
  const quint8 expected = m_nextIncomingSequence;
  m_nextIncomingSequence = static_cast<quint8>( sequence + 1 );
  if( sequence != expected && !handleSequenceGap( sequence, expected ) )
    return;

  m_incomingBuffer.append( QByteArrayView( chunk ).sliced( c_chunkSequenceBytes ) );
  drainBuffered();
}

bool BluetoothConnectionSocket::isLateChunk( const QByteArray& chunk ) noexcept
{
  return chunk.size() >= c_chunkSequenceBytes && chunk.at( 0 ) != 0;
}

bool BluetoothConnectionSocket::handleSequenceGap( quint8 sequence, quint8 expected )
{
  // **A gap is a broken stream**: the frame under way lost bytes, and the
  // bytes after it no longer start where a frame does. Before the
  // handshake no Hello completes from here; on an encrypted link it is the
  // one decode failure that closes, as a failed authentication does.
  const int lost = static_cast<quint8>( sequence - expected );
  if( !m_isHandshakeCompleted || m_isEncrypted )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "chunk" << sequence << "arrived where" << expected << "was due on this Bluetooth link --"
                            << lost << "chunk(s) missing, lost or never sent by a side that closed during a file: closing the connection";
    m_hasLostFraming = true;
    sendBye( m_isHandshakeCompleted ? LinkByeReason::AuthenticationFailed : LinkByeReason::HelloMalformed );
    emit abortRequest();
    return false;
  }
  // **Deliberately read on** on a clear link: no decode failure closes one,
  // and its next frames are read as they come, as before the number existed.
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "chunk" << sequence << "arrived where" << expected << "was due on this clear Bluetooth link --"
                          << lost << "chunk(s) lost on the air: reading on";
  return true;
}

void BluetoothConnectionSocket::drainBuffered()
{
  for( int frames_processed = 0; frames_processed < c_maxFramesPerFeed; ++frames_processed )
  {
    // Same frame-size ceiling as ConnectionSocket::onReadyRead() -- see FrameLimits.
    if( m_discardBytesRemaining > 0 )
    {
      const qint64 dropped = std::min<qint64>( m_discardBytesRemaining, m_incomingBuffer.size() );
      m_incomingBuffer.remove( 0, dropped );
      m_discardBytesRemaining -= dropped;
      if( m_discardBytesRemaining > 0 )
        return;
    }

    const std::optional<qint64> length = FrameLimits::announcedLength( m_incomingBuffer.left( FrameLimits::c_lengthPrefixBytes ) );
    if( !length.has_value() )
      return;
    if( !m_isHandshakeCompleted && *length > FrameLimits::c_maxHandshakeFrameBytes )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "expected HELLO but received a" << *length << "byte frame over this Bluetooth link";
      m_hasLostFraming = true;
      sendBye( LinkByeReason::HandshakeExpected );
      emit abortRequest();
      return;
    }
    // **On an encrypted link a length past the limit is a broken stream**: an
    // honest peer refuses to send such a frame, so these are payload bytes
    // read as a length -- a chunk lost on the air. Discarding them would
    // leave the connection open and deaf; it goes, as a failed
    // authentication does.
    if( *length > FrameLimits::c_maxFrameBytes && m_isHandshakeCompleted && m_isEncrypted )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a" << *length << "byte frame announced on an encrypted Bluetooth link"
                              << "-- the stream lost a chunk: closing the connection";
      m_hasLostFraming = true;
      sendBye( LinkByeReason::AuthenticationFailed );
      emit abortRequest();
      return;
    }
    if( *length > FrameLimits::c_maxFrameBytes )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a" << *length << "byte frame over this Bluetooth link"
                              << "-- over FrameLimits::c_maxFrameBytes, keeping the link open";
      m_incomingBuffer.remove( 0, FrameLimits::c_lengthPrefixBytes );
      m_discardBytesRemaining = *length;
      continue;
    }

    QDataStream stream( m_incomingBuffer );
    stream.setByteOrder( QDataStream::BigEndian );
    stream.setVersion( QDataStream::Qt_6_0 );

    stream.startTransaction();
    QByteArray frame;
    stream >> frame;

    if( !stream.commitTransaction() )
      return; // not enough bytes yet for a full frame

    m_incomingBuffer.remove( 0, static_cast<int>( stream.device()->pos() ) );

    handleFrame( frame );

    if( m_isAborted )
      return;
  }

  // Hit the batch cap but there is still buffered data: yield to the event
  // loop instead of continuing to hog this thread, and resume draining on
  // the next iteration -- mirrors ConnectionSocket::onReadyRead()'s own
  // requeue, since nothing will call feedIncomingChunk() again for bytes
  // that already arrived.
  if( !m_incomingBuffer.isEmpty() )
    QMetaObject::invokeMethod( this, &BluetoothConnectionSocket::drainBuffered, Qt::QueuedConnection );
}

void BluetoothConnectionSocket::handleFrame( const QByteArray& frame )
{
  if( !m_isHandshakeCompleted )
  {
    QByteArray hello_bytes;

    if( m_config.helloSeal.isValid() )
    {
      // A peer that does not read our seal's format answers our Hello with
      // its own version alone: the refusal a newer seal gets.
      if( const std::optional<quint8> version = HelloSeal::noticedVersion( frame ); version.has_value() && m_isDialer )
      {
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the peer on this Bluetooth link does not read our HELLO's seal format"
                                << static_cast<int>( HelloSeal::c_formatVersion ) << "-- its own is" << static_cast<int>( *version ) << "(unauthenticated): a newer BeeBEEP on one side, or another password";
        emit byeReceived( LinkByeReason::HelloSealNewer, QString() );
        scheduleClose();
        return;
      }
      HelloSeal::OpenResult result = m_config.helloSeal.open( HelloSeal::peerOf( localSealRole() ), frame, hello_bytes );
      // A dialer whose own Hello is out may meet the peer's opening Hello,
      // sealed as a dialer's too: two sides starting on one link at once.
      if( result != HelloSeal::OpenResult::Opened && m_isDialer && m_isHelloSent
          && m_config.helloSeal.open( HelloSeal::Role::Dialer, frame, hello_bytes ) == HelloSeal::OpenResult::Opened )
        result = HelloSeal::OpenResult::Opened;
      if( result != HelloSeal::OpenResult::Opened )
      {
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not open the HELLO from this Bluetooth link --" << HelloSeal::describe( result );
        // Only one result is told apart: a format above ours may be a newer
        // BeeBEEP, whose user must not be sent to check a right password.
        sendBye( result == HelloSeal::OpenResult::NewerVersion ? LinkByeReason::HelloSealNewer : LinkByeReason::NetworkPasswordMismatch );
        emit abortRequest();
        return;
      }
      m_isPeerSealOpened = true;
    }
    else if( m_config.requiresHelloSeal() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "has a network password but no key for it -- refusing the HELLO from this Bluetooth link";
      emit abortRequest();
      return;
    }
    else
    {
      hello_bytes = frame;
    }

    bool ok = false;
    const Message hello = Message::fromByteArray( hello_bytes, &ok );

    if( !ok || ( hello.type() != Message::Type::Hello && hello.type() != Message::Type::Bye ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "expected HELLO but received something else over this Bluetooth link";
      sendBye( LinkByeReason::HandshakeExpected );
      emit abortRequest();
      return;
    }

    if( hello.type() == Message::Type::Bye )
    {
      QString text;
      const LinkByeReason reason = unpackLinkBye( hello.data(), &text );
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received a Bye over this Bluetooth link --" << linkByeReasonName( reason )
                           << ( text.isEmpty() ? QString() : QStringLiteral( ": " ) + text );
      emit byeReceived( reason, text );
      scheduleClose();
      return;
    }

    processHandshakeFrame( hello, hello_bytes );
    return;
  }

  LinkFrameSeal::Failure failure = LinkFrameSeal::Failure::None;
  const QByteArray payload = m_frameSeal.open( frame, &failure );
  if( failure == LinkFrameSeal::Failure::Authentication )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "authentication failed for a frame from this Bluetooth link";
    m_hasLostFraming = true; // most likely a chunk lost inside the frame
    sendBye( LinkByeReason::AuthenticationFailed );
    emit abortRequest();
    return;
  }
  if( failure == LinkFrameSeal::Failure::Unpack )
  {
    // An encoding this build does not read, or a stream past the bound: that frame alone. Warned once per link.
    if( !m_hasWarnedUnpack )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame over this Bluetooth link that does not unpack (an encoding this build does not read, or past FrameLimits::c_maxUncompressedBytes); further ones at debug level";
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame over this Bluetooth link that does not unpack";
    m_hasWarnedUnpack = true;
    return;
  }

  bool ok = false;
  Message::DecodeError decode_error = Message::DecodeError::None;
  qint32 raw_type_value = 0;
  const Message message = Message::fromByteArray( payload, &ok, &decode_error, &raw_type_value );

  if( !ok )
  {
    // No decode failure closes the connection: not even a version below
    // the floor, so that no single byte of a frame can take a link
    // down -- on an unencrypted link a tamperer rewriting it could
    // reset the TCP connection anyway, on an encrypted one a changed
    // byte already failed the GCM tag above. See DecodeError.
    if( decode_error == Message::DecodeError::VersionBelowFloor )
    {
      if( !std::exchange( m_hasWarnedUndecodable, true ) )
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame below the oldest readable network format over this Bluetooth link -- keeping the connection open; further undecodable ones at debug level";
      else
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame below the oldest readable network format over this Bluetooth link";
      return;
    }

    if( decode_error == Message::DecodeError::TypeOutOfRange )
    {
      // Debug here: Core counts every one and logs once per (peer, type).
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received an unrecognized message type" << raw_type_value << "over this Bluetooth link";
      emit unsupportedMessageTypeReceived( raw_type_value );
      return;
    }

    if( !std::exchange( m_hasWarnedUndecodable, true ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a malformed frame over this Bluetooth link -- keeping the connection open; further undecodable ones at debug level";
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a malformed frame over this Bluetooth link";
    return;
  }

  switch( message.type() )
  {
  case Message::Type::Bye:
  {
    QString text;
    const LinkByeReason reason = unpackLinkBye( message.data(), &text );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received a Bye over this Bluetooth link --" << linkByeReasonName( reason )
                         << ( text.isEmpty() ? QString() : QStringLiteral( ": " ) + text );
    emit byeReceived( reason, text );
    scheduleClose();
    return;
  }
  case Message::Type::Ping:
    if( !sendData( Message( Message::Type::Pong ).toByteArray() ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PONG over this Bluetooth link";
    return;
  case Message::Type::Pong:
    return; // Swallowed: activityIdleMsecs() already reset by feedIncomingChunk(), nothing else to do.
  default:
    emit messageReceived( message );
    return;
  }
}

void BluetoothConnectionSocket::processHandshakeFrame( const Message& hello, const QByteArray& hello_bytes )
{
  bool ok = false;
  const HandshakeFrame frame = HandshakeFrame::fromByteArray( hello.data(), &ok );
  if( !ok )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received a malformed handshake message over this Bluetooth link";
    sendBye( LinkByeReason::HelloMalformed );
    emit abortRequest();
    return;
  }

  // **Two first messages crossing on one link** (both sides started at once): the central's opening wins, so the
  // side set to yield drops its own and answers; the other ignores the yielder's. Its own message sent back is
  // nobody's: the ephemeral key tells.
  if( frame.messageIndex == 1 && m_isDialer && mp_handshake )
  {
    if( frame.noiseMessage.left( NoiseHandshake::c_keySize ) == mp_handshake->localEphemeralKey() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received its own handshake message back over this Bluetooth link";
      sendBye( LinkByeReason::HelloMalformed );
      emit abortRequest();
      return;
    }
    if( !m_yieldsOnCrossing )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "both sides opened the handshake on this Bluetooth link -- the other one answers ours";
      return;
    }
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "both sides opened the handshake on this Bluetooth link -- answering the central's";
    mp_handshake.reset();
    m_isDialer = false;
  }

  if( frame.messageIndex == 1 )
  {
    if( m_isDialer || mp_handshake )
    {
      sendBye( LinkByeReason::HelloMalformed );
      emit abortRequest();
      return;
    }
    // **Who is answered**: XX would show our static key to whoever started it, so only while we search or let everyone find us.
    if( frame.pattern == NoisePattern::XX && m_config.answersStrangers && !m_config.answersStrangers() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not answering a handshake from a device it cannot know -- not searching, and not findable by everyone";
      sendBye( LinkByeReason::NotAnswered );
      emit abortRequest();
      return;
    }
    mp_handshake = std::make_unique<NoiseHandshake>( frame.pattern, false, prologue( frame.pattern ), m_staticKey );
  }
  else if( !mp_handshake || frame.pattern != mp_handshake->pattern() || frame.messageIndex != mp_handshake->nextMessageIndex() || mp_handshake->isMyTurn() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received a handshake message out of turn over this Bluetooth link";
    sendBye( LinkByeReason::HelloMalformed );
    emit abortRequest();
    return;
  }

  mp_handshake->mixHash( headerOf( hello_bytes, hello.data() ) );
  const QByteArray payload = mp_handshake->readMessage( frame.noiseMessage, &ok );
  if( !ok )
  {
    // An IK sealed to a key we do not hold, or a message changed on the way: nothing of ours goes out.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a handshake message over this Bluetooth link does not open";
    sendBye( frame.messageIndex == 1 ? LinkByeReason::NotAnswered : LinkByeReason::KeyExchangeFailed );
    emit abortRequest();
    return;
  }
  const bool has_payload = !payload.isEmpty() || frame.messageIndex > 1 || frame.pattern == NoisePattern::IK;
  const BluetoothHelloPayload peer_payload = has_payload ? BluetoothHelloPayload::fromByteArray( payload, &ok ) : BluetoothHelloPayload();
  // **One refusal for all three**: an IK that does not open, one from a key this side does not answer, one whose
  // stamp is not greater than the last this key's message 1 carried (a replay) -- the same Bye, the same bytes. The
  // one Diffie-Hellman more an opened message costs is far under a BLE connection interval, so the timing tells no
  // more than the bytes. The stamp is judged before the payload's shape, so even a malformed one tells nothing.
  if( frame.messageIndex == 1 && frame.pattern == NoisePattern::IK && m_config.answersKey
      && !m_config.answersKey( mp_handshake->remoteStaticKey(), has_payload && ok ? peer_payload.stamp() : 0 ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a handshake over this Bluetooth link from a key it does not answer, or replayed";
    sendBye( LinkByeReason::NotAnswered );
    emit abortRequest();
    return;
  }
  if( has_payload )
  {
    if( !ok )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received a malformed handshake payload over this Bluetooth link";
      sendBye( LinkByeReason::HelloMalformed );
      emit abortRequest();
      return;
    }
    if( !negotiate( peer_payload.intent() ) )
      return;
  }

  if( mp_handshake->isMyTurn() )
  {
    HelloIntent intent = localIntent( LinkEncryptionRule::effective( m_config.encryptionPolicy ), m_config.compressionPolicy );
    intent.runId = m_config.runId;
    if( !sendHandshakeMessage( BluetoothHelloPayload( intent ).toByteArray() ) )
      return;
    m_isHelloSent = true;
  }
  if( mp_handshake->isComplete() )
    completeHandshake();
}

bool BluetoothConnectionSocket::negotiate( const HelloIntent& peer_intent )
{
  const EncryptionPolicy encryption_policy = LinkEncryptionRule::effective( m_config.encryptionPolicy );
  const bool encryption_ok = negotiatePolicyAxis( encryption_policy == EncryptionPolicy::Forbidden,
                                                   encryption_policy == EncryptionPolicy::Required,
                                                   peer_intent.wantEncryption, peer_intent.requireEncryption,
                                                   m_isEncrypted );
  const bool compression_ok = negotiatePolicyAxis( m_config.compressionPolicy == CompressionPolicy::Forbidden,
                                                    m_config.compressionPolicy == CompressionPolicy::Required,
                                                    peer_intent.wantCompression, peer_intent.requireCompression,
                                                    m_isCompressed );
  if( !encryption_ok || !compression_ok )
  {
    const LinkByeReason reason = !encryption_ok ? LinkByeReason::EncryptionPolicyIncompatible : LinkByeReason::CompressionPolicyIncompatible;
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "closes this Bluetooth link --" << linkByeReasonName( reason );
    // Said beside the code, for the peer's log: the one refusal every older build may meet.
    sendBye( reason, !encryption_ok && encryption_policy == EncryptionPolicy::Required ? QStringLiteral( "this BeeBEEP requires encryption" ) : QString() );
    emit abortRequest();
    return false;
  }
  m_peerIntent = peer_intent;
  return true;
}

void BluetoothConnectionSocket::completeHandshake()
{
  QByteArray dialer_to_acceptor;
  QByteArray acceptor_to_dialer;
  // The dialer is Noise's initiator, whichever GATT end it is.
  if( !mp_handshake->split( dialer_to_acceptor, acceptor_to_dialer ) )
  {
    sendBye( LinkByeReason::KeyExchangeFailed );
    emit abortRequest();
    return;
  }
  // The Identity proof's key: both directions' keys bound to the handshake hash.
  const bool derived = LinkConfirmationKey::derive( c_confirmationLabel, dialer_to_acceptor, acceptor_to_dialer, mp_handshake->handshakeHash(),
                                                    m_linkConfirmationKey );
  if( derived )
    m_frameSeal.start( m_isCompressed, m_isEncrypted,
                       m_isDialer ? dialer_to_acceptor : acceptor_to_dialer,
                       m_isDialer ? acceptor_to_dialer : dialer_to_acceptor );
  SecretBytes::wipe( dialer_to_acceptor );
  SecretBytes::wipe( acceptor_to_dialer );
  if( !derived )
  {
    sendBye( LinkByeReason::KeyExchangeFailed );
    emit abortRequest();
    return;
  }
  m_peerStaticKey = mp_handshake->remoteStaticKey();
  m_hasAnsweredXx = !m_isDialer && mp_handshake->pattern() == NoisePattern::XX;
  m_peerRunId = m_peerIntent.runId;
  mp_handshake.reset();
  m_isHandshakeCompleted = true;
  emit handshakeCompleted();
}

bool BluetoothConnectionSocket::sendData( const QByteArray& data )
{
  if( !m_isHandshakeCompleted )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot send data before the handshake has completed";
    return false;
  }

  const QByteArray packed = m_frameSeal.pack( data );
  if( packed.isNull() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing to seal a message of" << data.size()
                            << "bytes for this Bluetooth link -- the seal is stopped, or the bytes are past FrameLimits::c_maxUncompressedBytes";
    return false;
  }
  // The type is read back from the caller's own plaintext bytes: packed may be compressed.
  return sendPacked( packed, Message::peekType( data ) );
}

bool BluetoothConnectionSocket::sendPacked( const QByteArray& packed, Message::Type frame_type )
{
  // The size is checked before encryption, so a refused frame takes no number.
  if( packed.size() + m_frameSeal.encryptionOverhead() > FrameLimits::c_maxFrameBytes )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing to send a frame of" << packed.size() + m_frameSeal.encryptionOverhead()
                            << "bytes over this Bluetooth link -- over FrameLimits";
    return false;
  }
  // **Waiting only on a link that lets its writes out by the clock** (an
  // Android peripheral): all of a file's frames would otherwise be in the
  // way of a text written after them.
  if( m_sendQueue.isEmpty() && m_link.takesFrames() )
    return writePacked( packed, frame_type );

  const SmartSendClass::Class send_class = SmartSendClass::classFor( frame_type, std::nullopt );
  const LinkSendQueue::Entry entry{ packed, FrameLimits::c_lengthPrefixBytes + packed.size() + m_frameSeal.encryptionOverhead(), frame_type, send_class };
  // One Pong owed at a time, the newest, and a bound on what a peer can make us queue: as on the network (ConnectionSocket::sendFrame()).
  if( frame_type == Message::Type::Pong && m_sendQueue.replaceWaitingControl( entry ).has_value() )
    return true;
  if( send_class != SmartSendClass::Class::Bulk
      && m_sendQueue.queuedBytes( SmartSendClass::Class::Control ) + m_sendQueue.queuedBytes( SmartSendClass::Class::Media ) + entry.wireBytes > c_maxQueuedBytes )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "more than" << c_maxQueuedBytes << "bytes would wait for this Bluetooth link -- closing the connection";
    sendBye( LinkByeReason::KeepaliveTimeout );
    emit abortRequest();
    return false;
  }
  m_sendQueue.enqueue( entry );
  return true;
}

void BluetoothConnectionSocket::pumpSendQueue()
{
  while( !m_isAborted && m_link.takesFrames() )
  {
    const std::optional<LinkSendQueue::Entry> entry = m_sendQueue.takeNext();
    if( !entry.has_value() || !writePacked( entry->payload, entry->type ) )
      return;
  }
}

bool BluetoothConnectionSocket::writePacked( const QByteArray& packed, Message::Type frame_type )
{
  // Sealed at the write, so the seal's order is the write order and its
  // counter counts frames, never chunks.
  const QByteArray payload = m_frameSeal.encrypt( packed );
  if( payload.isNull() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal a message for this Bluetooth link -- closing it";
    scheduleClose();
    return false;
  }

  if( !sendFrame( payload ) )
    return false;

  // The same rule as ConnectionSocket's, at the only place here that
  // still knows the plaintext type -- see Message::expectsAnAnswer().
  if( Message::expectsAnAnswer( frame_type ) )
    m_keepaliveClock.noteAnswerExpectingWrite();

  return true;
}

int BluetoothConnectionSocket::activityIdleMsecs() const
{
  if( m_isAborted )
    return 0;

  // The same rule and the same clock as ConnectionSocket: what the peer
  // said, never what we wrote, monotonic.
  const qint64 bounded_msecs = qBound( qint64{ 0 }, m_keepaliveClock.msecsSinceLastRead(), qint64{ std::numeric_limits<int>::max() } );
  return static_cast<int>( bounded_msecs );
}

void BluetoothConnectionSocket::sendPing()
{
  if( !sendData( Message( Message::Type::Ping ).toByteArray() ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PING over this Bluetooth link";
    return; // the write never happened, so nothing is being waited for
  }

  // No flag to suppress the Ping's own write: a write of any kind moves
  // nothing in KeepaliveClock.
  m_keepaliveClock.notePingSent();
  m_pingSentTimer.start();
}

bool BluetoothConnectionSocket::checkPongTimeout()
{
  if( activityIdleMsecs() < m_config.pongTimeoutMsecs || ( m_heldTimer.isValid() && m_heldTimer.elapsed() < m_config.pongTimeoutMsecs ) )
    return false;

  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "no activity over this Bluetooth link for" << m_config.pongTimeoutMsecs << "ms -- treating the connection as dead";
  sendBye( LinkByeReason::KeepaliveTimeout );
  emit abortRequest();
  return true;
}

bool BluetoothConnectionSocket::checkStalledFrame()
{
  // **A frame begun that stops getting bytes is a broken stream on an
  // encrypted link**: a chunk lost on the air leaves payload read as a
  // length, and one under the limit (about once in 512) waits for bytes
  // that never come. Sooner than the pong timeout, which ends a silent
  // link anyway. A peer that keeps writing shows the loss sooner: its next
  // chunk's number is out of turn (handleSequenceGap()). This is for the
  // chunk lost last, after which nothing comes.
  if( m_config.stalledFrameMsecs <= 0 || !m_isEncrypted || m_incomingBuffer.isEmpty() || !m_lastChunkTimer.isValid()
      || m_lastChunkTimer.elapsed() < m_config.stalledFrameMsecs )
    return false;

  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a frame on this encrypted Bluetooth link got no byte for" << m_lastChunkTimer.elapsed() << "ms with"
                          << m_incomingBuffer.size() << "byte(s) of it here -- the stream lost a chunk: closing the connection";
  m_hasLostFraming = true;
  sendBye( LinkByeReason::AuthenticationFailed );
  emit abortRequest();
  return true;
}

void BluetoothConnectionSocket::onTickEvent()
{
  if( m_isAborted )
    return;

  if( !m_isHandshakeCompleted )
    return;

  // **What we wrote is still here**, let out by the clock: the peer has
  // not had our question, so its silence says nothing. A long frame at a
  // slowed pace takes longer than the pong timeout. The clock empties it
  // whatever the peer does, so the judgement is only put off.
  if( !m_link.takesFrames() )
  {
    m_heldTimer.start();
    if( !m_keepaliveClock.isNotResponding() )
      m_keepaliveClock.restartProbe();
    static_cast<void>( checkStalledFrame() );
    return;
  }

  if( checkPongTimeout() )
    return;

  if( checkStalledFrame() )
    return;

  // The probe on send, as on the network transport.
  if( m_keepaliveClock.probePingIsDue( m_config.probeSilenceMsecs ) )
  {
    sendPing();
    return;
  }

  if( m_keepaliveClock.takeNotRespondingTransition( m_config.probeSilenceMsecs ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "this Bluetooth peer has not answered for"
                          << m_keepaliveClock.msecsSinceLastRead() << "ms -- reporting it as not responding";
    emit peerNotResponding();
  }

  if( activityIdleMsecs() < m_config.pingIdleMsecs )
    return;

  // Monotonic, like ConnectionSocket's: a clock change must not suppress
  // a retry for an hour, nor let one through on every tick.
  if( m_pingSentTimer.isValid() && m_pingSentTimer.elapsed() < m_config.pingRetryIntervalMsecs )
    return;

  sendPing();
}
