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

#include "LegacyConnectionSocket.h"
#include "CircleSight.h"
#include "LegacyCodec.h"
#include "Log.h"
#include "LogText.h"

#include <QNetworkProxy>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <limits>

namespace
{

/** Same bound, and same reason, as ConnectionSocket's: one burst of pipelined frames must not starve the event loop. */
constexpr int c_maxFramesPerReadyRead = 64;

/** Both HELLOs use a 16-bit outer length, every later frame a 32-bit one (old `DATA_BLOCK_SIZE_16`/`_32`). */
constexpr int c_handshakeLengthBytes = 2;
constexpr int c_sessionLengthBytes = 4;

/** The inner length is the one `QDataStream << QByteArray` writes. */
constexpr int c_innerLengthBytes = 4;

/** The largest payload a 16-bit outer length can describe. */
constexpr qint64 c_maxHandshakePayloadBytes = std::numeric_limits<quint16>::max() - c_innerLengthBytes;

/** A null QByteArray serializes its inner length as 0xFFFFFFFF; the old writer never sends one. */
constexpr quint32 c_nullByteArrayLength = 0xFFFFFFFFu;

/** "BEE-CIAO" followed by U+2029 in UTF-8: how every decrypted HELLO starts. */
constexpr char c_helloPrefix[] = "BEE-CIAO\xE2\x80\xA9";
constexpr int c_helloPrefixBytes = sizeof( c_helloPrefix ) - 1;

constexpr QLatin1StringView c_controlText( "*" );

} // anonymous namespace


LegacyConnectionSocket::SniffResult LegacyConnectionSocket::sniffInboundHandshake( const QByteArray& first_bytes )
{
  if( first_bytes.size() < c_handshakeLengthBytes + c_innerLengthBytes )
    return SniffResult::NeedMoreBytes;

  // Read from a copy: GCC's Release build cannot tell that the size check
  // above rules out QByteArray's shared empty buffer, and warns.
  std::array<uchar, c_handshakeLengthBytes + c_innerLengthBytes> lengths{};
  std::copy_n( first_bytes.cbegin(), lengths.size(), lengths.begin() );
  const quint16 outer_length = qFromBigEndian<quint16>( lengths.data() );
  const quint32 inner_length = qFromBigEndian<quint32>( lengths.data() + c_handshakeLengthBytes );
  if( static_cast<qint64>( outer_length ) != static_cast<qint64>( inner_length ) + c_innerLengthBytes )
    return SniffResult::NotLegacy;

  if( first_bytes.size() < c_sniffBytes )
    return SniffResult::NeedMoreBytes;

  const LegacyCipher handshake_cipher;
  const QByteArray first_block = handshake_cipher.decrypt( first_bytes.mid( c_handshakeLengthBytes + c_innerLengthBytes, LegacyCipher::c_blockSize ) );
  return first_block.startsWith( QByteArrayView( c_helloPrefix, c_helloPrefixBytes ) ) ? SniffResult::Legacy : SniffResult::NotLegacy;
}

LegacyConnectionSocket::LegacyConnectionSocket( const Config& config, QObject* parent )
 : QTcpSocket( parent ),
   m_config( config )
{
  setObjectName( "LegacyConnectionSocket" );

  // No socket options here: there is no socket yet, and Qt drops an option set before one exists (applySocketOptions()).
  setProxy( QNetworkProxy::NoProxy ); // P2P LAN traffic must never go through a system proxy

  connect( this, &QAbstractSocket::connected, this, &LegacyConnectionSocket::applySocketOptions );
  connect( this, &QAbstractSocket::connected, this, [ this ]() { sendHello( nullptr ); } ); // we dialed: we speak first
  connect( this, &QIODevice::readyRead, this, &LegacyConnectionSocket::onReadyRead );
  connect( this, &QAbstractSocket::bytesWritten, this, &LegacyConnectionSocket::onBytesWritten );
}

void LegacyConnectionSocket::applySocketOptions()
{
  setSocketOption( QAbstractSocket::LowDelayOption, m_config.useLowDelay ? 1 : 0 );
  setSocketOption( QAbstractSocket::KeepAliveOption, m_config.useKeepAlive ? 1 : 0 );
}

void LegacyConnectionSocket::connectToNetworkAddress( const NetworkAddress& network_address )
{
  m_isAborted = false;
  m_isRefusedOutOfSight = false;
  m_isRefusedForPassword = false;
  m_networkAddress = network_address;
  m_isServerSocket = false;
  m_isHelloSent = false;
  m_isHandshakeCompleted = false;
  m_isRawFrameMode = false;
  m_tickCounter = 0;
  m_suppressActivityOnNextWrite = false;
  m_lastPingSentDateTime = QDateTime();
  mp_sessionCipher.reset();
  m_keys.create();

  connectToHost( network_address.hostAddress(), network_address.hostPort() );
}

void LegacyConnectionSocket::initSocket( qintptr socket_descriptor )
{
  m_isAborted = false;
  m_isRefusedOutOfSight = false;
  m_isRefusedForPassword = false;
  setSocketDescriptor( socket_descriptor );
  applySocketOptions();
  m_networkAddress.setHostAddress( peerAddress() );
  m_networkAddress.setHostPort( peerPort() );
  m_isServerSocket = true;
  m_isHelloSent = false;
  m_isHandshakeCompleted = false;
  m_isRawFrameMode = false;
  m_tickCounter = 0;
  m_suppressActivityOnNextWrite = false;
  m_lastPingSentDateTime = QDateTime();
  mp_sessionCipher.reset();
  m_keys.create();

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "accepted inbound legacy connection from" << qPrintable( m_networkAddress.toString() );
}

bool LegacyConnectionSocket::sendMessage( const LegacyMessage& message )
{
  if( m_isAborted || !m_isHandshakeCompleted || !mp_sessionCipher )
    return false;

  const QByteArray plain = LegacyCodec::encode( message );
  if( plain.isEmpty() )
    return false;

  return writeFrame( mp_sessionCipher->encrypt( plain ) );
}

bool LegacyConnectionSocket::enterRawFrameMode()
{
  if( m_isAborted || !m_isHandshakeCompleted || !mp_sessionCipher )
    return false;

  m_isRawFrameMode = true;
  return true;
}

bool LegacyConnectionSocket::sendRawFrame( const QByteArray& payload )
{
  if( !m_isRawFrameMode || m_isAborted || !mp_sessionCipher || payload.isEmpty() )
    return false;

  return writeFrame( mp_sessionCipher->encrypt( payload ) );
}

void LegacyConnectionSocket::flushAll()
{
  onReadyRead();
  flush();
}

void LegacyConnectionSocket::closeConnection()
{
  if( isOpen() )
  {
    flushAll();
    close();
  }
  m_keys.reset();
  mp_sessionCipher.reset();
  m_isHandshakeCompleted = false;
  m_isAborted = true;
}

void LegacyConnectionSocket::abortConnection()
{
  m_isAborted = true;
  m_keys.reset();
  mp_sessionCipher.reset();
  m_isHandshakeCompleted = false;
  abort();
}

void LegacyConnectionSocket::onReadyRead()
{
  if( m_isAborted )
    return;

  m_latestActivityDateTime = QDateTime::currentDateTimeUtc();
  if( bytesAvailable() > 0 )
    m_receivedAnyByte = true;

  for( int frames_processed = 0; frames_processed < c_maxFramesPerReadyRead; ++frames_processed )
  {
    QByteArray payload;
    const FrameRead frame_read = readFrame( payload );
    if( frame_read == FrameRead::NeedMoreBytes )
      return;

    if( frame_read == FrameRead::Malformed )
    {
      refuse( "sent a frame whose length prefixes are inconsistent or too large" );
      return;
    }

    handleFrame( payload );

    if( m_isAborted )
      return;
  }

  if( bytesAvailable() > 0 )
    QMetaObject::invokeMethod( this, &LegacyConnectionSocket::onReadyRead, Qt::QueuedConnection );
}

LegacyConnectionSocket::FrameRead LegacyConnectionSocket::readFrame( QByteArray& payload )
{
  // The old ConnectionSocket::readBlock(): an outer length (16-bit until the
  // HELLO pair is done, 32-bit after), counting the inner length too, then a
  // serialized QByteArray. Peeked first, so nothing is consumed until the
  // whole frame is there.
  const int outer_length_bytes = m_isHandshakeCompleted ? c_sessionLengthBytes : c_handshakeLengthBytes;
  const QByteArray header = peek( outer_length_bytes + c_innerLengthBytes );
  if( header.size() < outer_length_bytes + c_innerLengthBytes )
    return FrameRead::NeedMoreBytes;

  const qint64 outer_length = m_isHandshakeCompleted ? static_cast<qint64>( qFromBigEndian<quint32>( header.constData() ) )
                                                     : static_cast<qint64>( qFromBigEndian<quint16>( header.constData() ) );
  const quint32 inner_length = qFromBigEndian<quint32>( header.constData() + outer_length_bytes );

  if( inner_length == c_nullByteArrayLength || outer_length != static_cast<qint64>( inner_length ) + c_innerLengthBytes )
    return FrameRead::Malformed;

  if( static_cast<qint64>( inner_length ) > m_config.maxFrameBytes )
    return FrameRead::Malformed;

  if( bytesAvailable() < outer_length_bytes + outer_length )
    return FrameRead::NeedMoreBytes;

  skip( outer_length_bytes + c_innerLengthBytes );
  payload = read( inner_length );
  return FrameRead::Frame;
}

bool LegacyConnectionSocket::writeFrame( const QByteArray& payload )
{
  // The old ConnectionSocket::serializeData().
  const bool is_session = m_isHandshakeCompleted;
  if( !is_session && payload.size() > c_maxHandshakePayloadBytes )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot fit a" << payload.size() << "byte HELLO in a 16-bit frame for" << qPrintable( m_networkAddress.toString() );
    return false;
  }

  const int outer_length_bytes = is_session ? c_sessionLengthBytes : c_handshakeLengthBytes;
  QByteArray block( outer_length_bytes + c_innerLengthBytes, Qt::Uninitialized );
  const quint32 outer_length = static_cast<quint32>( payload.size() + c_innerLengthBytes );
  if( is_session )
    qToBigEndian<quint32>( outer_length, block.data() );
  else
    qToBigEndian<quint16>( static_cast<quint16>( outer_length ), block.data() );
  qToBigEndian<quint32>( static_cast<quint32>( payload.size() ), block.data() + outer_length_bytes );
  block.append( payload );

  if( write( block ) != block.size() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "I/O error writing to" << qPrintable( m_networkAddress.toString() );
    return false;
  }

  flush();
  return true;
}

void LegacyConnectionSocket::handleFrame( const QByteArray& payload )
{
  if( !m_isHandshakeCompleted )
  {
    processHello( payload );
    return;
  }

  if( m_isRawFrameMode )
  {
    emit rawFrameReceived( mp_sessionCipher->decrypt( payload ) );
    return;
  }

  bool ok = false;
  const LegacyMessage message = LegacyCodec::decode( mp_sessionCipher->decrypt( payload ), &ok );
  if( !ok )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropped an undecodable or unknown legacy message from" << qPrintable( m_networkAddress.toString() );
    return;
  }

  switch( message.type )
  {
  case LegacyMessage::Type::Ping:
    if( !sendControl( LegacyMessage::Type::Pong, LegacyMessage::c_idPong ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PONG to" << qPrintable( m_networkAddress.toString() );
    return;
  case LegacyMessage::Type::Pong:
    return;
  case LegacyMessage::Type::Hello:
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropped a second HELLO from" << qPrintable( m_networkAddress.toString() );
    return;
  default:
    emit messageReceived( message );
    return;
  }
}

void LegacyConnectionSocket::processHello( const QByteArray& payload )
{
  // The old ConnectionSocket::checkHelloMessage() and createCipherKey(),
  // with the password check of Protocol::createUser() moved in front of the
  // answer: a peer that fails it gets no HELLO from us at all.
  bool ok = false;
  const LegacyMessage message = LegacyCodec::decode( m_handshakeCipher.decrypt( payload ), &ok );
  if( !ok || message.type != LegacyMessage::Type::Hello )
  {
    refuse( "sent something other than a valid HELLO" );
    return;
  }

  LegacyHello hello = LegacyCodec::helloFromMessage( message, &ok );
  if( !ok )
  {
    refuse( "sent a HELLO with missing or malformed fields" );
    return;
  }

  if( hello.protocolVersion < LegacyCodec::c_minimumProtocolVersion )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "peer protocol version" << hello.protocolVersion
                           << "is below" << LegacyCodec::c_minimumProtocolVersion;
    refuse( "runs a BeeBEEP older than 5.8.4 (no ECDH)" );
    return;
  }

  // **A pre-native BeeBEEP 6 is admitted as a 5.x** (the 5.99.0 beta): it
  // cannot link natively with this version, and dials here because it
  // took our BEE-BEEP for a 5.x's. Its uuid-shaped hash is made an old
  // generation's at once, so it never claims the native identity it names.
  m_isPeerPreNative = LegacyCodec::isPreNativeNewGeneration( hello );
  if( m_isPeerPreNative )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "admits legacy peer" << qPrintable( m_networkAddress.toString() )
                         << "as a 5.x: a BeeBEEP" << qPrintable( hello.appVersion ) << "that cannot link natively";
    hello = LegacyCodec::asOldGenerationHello( hello );
  }
  else if( hello.protocolVersion >= LegacyCodec::c_bridgeProtocolVersion )
  {
    // Another bridge: two new-generation clients also hear each other's
    // legacy datagram, and must never end up with a legacy connection
    // alongside their native one.
    refuse( "is a new-generation BeeBEEP, reachable natively" );
    return;
  }

  if( hello.encryptionDisabled )
  {
    refuse( "has connection encryption disabled" );
    return;
  }

  if( hello.passwordHash != LegacyCodec::passwordHash( hello.nickname, m_config.networkPassword ) )
  {
    // Said by the owner, once per host: a 5.x under another password dials again whenever it hears us.
    m_isRefusedForPassword = true;
    refuse( "uses a different network password", false );
    return;
  }

  if( hello.publicKey.isEmpty() )
  {
    refuse( "sent no public key" );
    return;
  }

  // Where the old client checked its own filter, and like it with nothing
  // sent back: the old protocol has no refusal message. Only where circles
  // count from this link's end: elsewhere a peer is in sight whatever either
  // side declares, as a native one is.
  if( circlesCount() && !CircleSight::accepts( CircleSight::Facts{ m_config.localCircles }, CircleSight::Facts{ LegacyCodec::circlesFromWorkgroups( hello.workgroups ) } ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refuses legacy peer" << qPrintable( m_networkAddress.toString() )
                         << "out of sight: our circles do not accept its workgroups" << hello.workgroups;
    m_isRefusedOutOfSight = true;
    m_isAborted = true;
    emit abortRequest();
    return;
  }

  if( !m_isHelloSent )
  {
    sendHello( &hello );
    if( m_isAborted || !m_isHelloSent )
      return;
  }

  if( !m_keys.generateSharedKey( hello.publicKey ) )
  {
    refuse( "sent a public key that yields no shared key" );
    return;
  }

  // Old: m_datastreamVersion = min(peer, own) when the peer sent one, else 0.
  const int datastream_version = hello.datastreamVersion > 0 ? qMin( hello.datastreamVersion, LegacyCodec::c_bridgeDatastreamVersion ) : 0;
  mp_sessionCipher = std::make_unique<LegacyCipher>( LegacyKeyExchange::cipherKey( m_keys.sharedKey(), datastream_version ) );
  m_keys.reset();

  m_peerHello = hello;
  if( m_isServerSocket )
    m_networkAddress.setHostPort( hello.listenerPort );
  m_isHandshakeCompleted = true;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "completed the legacy handshake with" << qPrintable( LogText::quoted( hello.nickname ) )
                       << "at" << qPrintable( m_networkAddress.toString() ) << "protocol" << hello.protocolVersion
                       << "datastream" << datastream_version;
  emit handshakeCompleted( m_peerHello );
}

void LegacyConnectionSocket::refuse( const char* reason, bool logged )
{
  if( logged )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses legacy peer" << qPrintable( m_networkAddress.toString() ) << "because it" << reason;
  m_isAborted = true;
  emit abortRequest();
}

QString LegacyConnectionSocket::workgroupsToName( const CircleList& ours, bool circles_count, const LegacyHello* peer_hello )
{
  if( circles_count )
    return LegacyCodec::workgroupsFromCircles( ours );
  if( !peer_hello )
    return QString();
  const CircleList theirs = LegacyCodec::circlesFromWorkgroups( peer_hello->workgroups );
  CircleList shared;
  for( const CircleName& name : ours.names() )
  {
    if( theirs.contains( name.text() ) )
      static_cast<void>( shared.add( name.text() ) );
  }
  return LegacyCodec::workgroupsFromCircles( shared );
}

bool LegacyConnectionSocket::circlesCount() const
{
  return !m_config.circlesCountFrom || m_config.circlesCountFrom( localAddress() );
}

void LegacyConnectionSocket::sendHello( const LegacyHello* peer_hello )
{
  LegacyHello hello = m_config.localHello;
  hello.workgroups = workgroupsToName( m_config.localCircles, circlesCount(), peer_hello );
  // To a pre-native BeeBEEP 6, below the protocol its own bridge refuses: we answer it as a 5.x.
  hello.protocolVersion = m_isPeerPreNative ? qMin( m_config.announcedProtocolVersion, LegacyCodec::c_preNativeAnswerProtocolVersion )
                                            : m_config.announcedProtocolVersion;
  hello.datastreamVersion = LegacyCodec::c_bridgeDatastreamVersion;
  hello.publicKey = m_keys.publicKey();
  hello.passwordHash = LegacyCodec::passwordHash( hello.nickname, m_config.networkPassword );
  hello.encryptionDisabled = false;
  hello.compressed = false;

  if( writeFrame( m_handshakeCipher.encrypt( LegacyCodec::encode( LegacyCodec::helloMessage( hello ) ) ) ) )
  {
    m_isHelloSent = true;
    return;
  }

  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send HELLO to" << qPrintable( m_networkAddress.toString() );
  m_isAborted = true;
  emit abortRequest();
}

bool LegacyConnectionSocket::sendControl( LegacyMessage::Type type, quint64 id )
{
  LegacyMessage message;
  message.type = type;
  message.id = id;
  message.text = c_controlText;
  message.timestamp = QDateTime::currentDateTimeUtc();
  return sendMessage( message );
}

void LegacyConnectionSocket::onBytesWritten( qint64 )
{
  // See ConnectionSocket::onBytesWritten(): a ping going out must not reset
  // the very clock that decides the peer has gone silent.
  if( m_suppressActivityOnNextWrite )
  {
    m_suppressActivityOnNextWrite = false;
    return;
  }

  m_latestActivityDateTime = QDateTime::currentDateTimeUtc();
}

int LegacyConnectionSocket::activityIdleMsecs() const
{
  if( m_isAborted || !m_latestActivityDateTime.isValid() )
    return 0;

  const qint64 idle_msecs = m_latestActivityDateTime.msecsTo( QDateTime::currentDateTimeUtc() );
  return static_cast<int>( qBound( qint64{ 0 }, idle_msecs, qint64{ std::numeric_limits<int>::max() } ) );
}

void LegacyConnectionSocket::sendPing()
{
  m_suppressActivityOnNextWrite = true;

  if( !sendControl( LegacyMessage::Type::Ping, LegacyMessage::c_idPing ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PING to" << qPrintable( m_networkAddress.toString() );
    m_suppressActivityOnNextWrite = false;
    return;
  }

  m_lastPingSentDateTime = QDateTime::currentDateTimeUtc();
}

bool LegacyConnectionSocket::checkHandshakeTimeout()
{
  if( m_tickCounter < m_config.tickIntervalConnectionTimeout )
    return false;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "gives up on" << qPrintable( m_networkAddress.toString() )
                       << "after" << m_tickCounter << "ticks without a completed HELLO pair";
  m_isAborted = true;
  emit abortRequest();
  return true;
}

bool LegacyConnectionSocket::checkPongTimeout()
{
  if( activityIdleMsecs() < m_config.pongTimeoutMsecs )
    return false;

  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "no activity from" << qPrintable( m_networkAddress.toString() )
                         << "for" << m_config.pongTimeoutMsecs << "ms -- treating the legacy connection as dead";
  m_isAborted = true;
  emit abortRequest();
  return true;
}

void LegacyConnectionSocket::onTickEvent()
{
  if( m_isAborted )
    return;

  m_tickCounter++;

  if( !m_isHandshakeCompleted )
  {
    (void)checkHandshakeTimeout();
    return;
  }

  if( m_isRawFrameMode )
    return; // no keepalive on a file socket, see the class comment

  if( checkPongTimeout() )
    return;

  if( activityIdleMsecs() < m_config.pingIdleMsecs )
    return;

  if( m_lastPingSentDateTime.isValid() &&
      m_lastPingSentDateTime.msecsTo( QDateTime::currentDateTimeUtc() ) < m_config.pingRetryIntervalMsecs )
    return;

  sendPing();
}
