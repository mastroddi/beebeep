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

#include "ConnectionSocket.h"
#include "PingPong.h"
#include "FrameLimits.h"
#include "HelloPayload.h"
#include "SecretBytes.h"
#include "LinkStaticKeyInterface.h"
#include "LinkEncryptionRule.h"
#include "Log.h"
#include "NetworkStats.h"
#include "SecurityManager.h"

#include <QDataStream>
#include <QNetworkProxy>
#include <QRandomGenerator>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

#if defined( Q_OS_UNIX )
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#elif defined( Q_OS_WIN )
#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break every std::max after it
#endif
#include <winsock2.h>
#endif

namespace
{

/**
 * Upper bound on frames drained from the socket in one onReadyRead() call. A
 * peer that pipelines many frames in a single burst could otherwise keep this
 * loop running for as long as buffered data lasts, starving every other
 * socket and timer on the same event loop. Past this many frames, the rest
 * is picked up on a fresh event loop iteration instead (see onReadyRead()).
 */
constexpr int c_maxFramesPerReadyRead = 64;

} // anonymous namespace


ConnectionSocket::ConnectionSocket( SecurityManager& security_manager, const LinkStaticKeyInterface& static_key, const Config& config,
                                    quint16 local_listen_port, QObject* parent )
  : QTcpSocket( parent )
  , m_securityManager( security_manager )
  , m_staticKey( static_key )
  , m_config( config )
  , m_localListenPort( local_listen_port )
{
  setObjectName( "ConnectionSocket" );

  // No socket options here: there is no socket yet, and Qt drops an option set before one exists (applySocketOptions()).
  setProxy( QNetworkProxy::NoProxy ); // P2P LAN traffic must never go through a system proxy
  m_sendQueue.setMediaBytesPerBulkFrame( m_config.linkMediaBytesPerBulkFrame );

  connect( this, &QAbstractSocket::connected, this, &ConnectionSocket::applySocketOptions );
  connect( this, &QAbstractSocket::connected, this, &ConnectionSocket::sendHello );
  connect( this, &QIODevice::bytesWritten, this, &ConnectionSocket::pumpSendQueue );
  connect( this, &QIODevice::readyRead, this, &ConnectionSocket::onReadyRead );
  // Recorded only (DialEndFacts): nothing acts on a socket error here.
  connect( this, &QAbstractSocket::errorOccurred, this, [ this ]( QAbstractSocket::SocketError socket_error )
  {
    if( !m_firstSocketError.has_value() )
      m_firstSocketError = socket_error;
  } );
}

void ConnectionSocket::initSocket( qintptr socket_descriptor )
{
  m_isAborted = false;
  dropSendQueue();
  setSocketDescriptor( socket_descriptor );
  applySocketOptions();
  boundReadBufferUntilHandshake();
  m_networkAddress.setHostAddress( peerAddress() );
  m_networkAddress.setHostPort( peerPort() );
  m_isServerSocket = true;
  m_tickCounter = 0;
  // The handshake's bound holds here too: a client that connects and never
  // says Hello would otherwise hold one of its host's handshake slots for
  // as long as it likes.
  m_checkConnectionTimeout = true;
  m_timedOutConnecting = false;
  m_timedOutHandshaking = false;
  m_sentByeReason.reset();
  m_isWriteShutDown = false;
  m_firstSocketError.reset();
  m_keepaliveGaveUp = false;
  m_keepaliveClock.reset();
  m_isHelloSent = false;
  m_isPeerSealOpened = false;
  m_isHelloRefusalHeld = false;
  m_isHandshakeCompleted = false;
  m_frameSeal.stop();
  m_linkId = 0; // the dialer names the link, see processHello()
  m_discardBytesRemaining = 0;
  m_peerStaticKey.clear();
  m_peerRunId.clear();
  SecretBytes::wipe( m_linkConfirmationKey );
  m_linkConfirmationKey.clear();
  mp_handshake = std::make_unique<LinkHandshake>( false, m_staticKey );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "accepted inbound connection from" << qPrintable( m_networkAddress.toString() )
           << "on our own listening port" << m_localListenPort;
}

void ConnectionSocket::connectToNetworkAddress( const NetworkAddress& network_address )
{
  m_isAborted = false;
  m_networkAddress = network_address;
  m_tickCounter = 0;
  m_checkConnectionTimeout = true;
  m_timedOutConnecting = false;
  m_timedOutHandshaking = false;
  m_sentByeReason.reset();
  m_isWriteShutDown = false;
  m_firstSocketError.reset();
  m_keepaliveGaveUp = false;
  m_keepaliveClock.reset();
  m_isServerSocket = false;
  m_isHelloSent = false;
  m_isPeerSealOpened = false;
  m_isHelloRefusalHeld = false;
  m_helloRefusalDelayMsecs = 0;
  boundReadBufferUntilHandshake();
  m_isHandshakeCompleted = false;
  m_frameSeal.stop();
  dropSendQueue();
  m_linkId = 0;
  while( m_linkId == 0 )
    m_linkId = QRandomGenerator::global()->generate64();
  m_discardBytesRemaining = 0;
  m_peerStaticKey.clear();
  m_peerRunId.clear();
  SecretBytes::wipe( m_linkConfirmationKey );
  m_linkConfirmationKey.clear();
  mp_handshake = std::make_unique<LinkHandshake>( true, m_staticKey );

  // The connect's own bound (5 s), on a timer of its own rather than the
  // 1 s tick; the handshake after it keeps the tick-driven
  // checkConnectionTimeout(). The generation ignores a timer left over
  // from an earlier use of this socket.
  const quint64 dial_generation = ++m_dialGeneration;
  QTimer::singleShot( m_config.connectTimeoutMsecs, this, [ this, dial_generation ]() { checkConnectTimeout( dial_generation ); } );

  connectToHost( network_address.hostAddress(), network_address.hostPort() );
}

void ConnectionSocket::checkConnectTimeout( quint64 dial_generation )
{
  if( dial_generation != m_dialGeneration || m_isAborted )
    return;
  if( state() != QAbstractSocket::HostLookupState && state() != QAbstractSocket::ConnectingState )
    return; // connected, or already failed on its own

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no answer from" << qPrintable( m_networkAddress.toString() )
                        << "within" << m_config.connectTimeoutMsecs << "ms -- giving the dial up";
  m_timedOutConnecting = true;
  disconnectFromHost();
  emit disconnected();
}

void ConnectionSocket::abortConnection( bool may_linger )
{
  m_isAborted = true;
  if( !m_isLingering && may_linger && isLingerDue() )
  {
    writeQueuedAheadOfClose();
    startLinger();
  }
  dropSendQueue();
  mp_handshake.reset();
  m_frameSeal.stop();
  m_isHandshakeCompleted = false;
  if( m_isLingering && !may_linger )
    endLinger();
  else if( !m_isLingering )
    abort();
}

void ConnectionSocket::closeConnection()
{
  if( isOpen() && !m_isLingering )
  {
    flushAll();
    writeQueuedAheadOfClose();
    // **No close waits without a bound**: bytes a peer never reads (one
    // that said its Bye and stopped reading) would keep a plain close()
    // in ClosingState for ever, with no disconnected() for the owner. They
    // get the linger's bound, or none at all.
    const bool is_unwritten = bytesToWrite() > 0;
    if( isLingerDue() || ( is_unwritten && m_config.closeLingerMsecs > 0 && state() == QAbstractSocket::ConnectedState ) )
      startLinger();
    else if( is_unwritten )
      abort();
    else
      close();
  }
  else if( !m_isLingering && ( state() == QAbstractSocket::HostLookupState || state() == QAbstractSocket::ConnectingState ) )
  {
    // A dial still connecting: its timeout returns on m_isAborted, so the close is now, told as that timeout tells it.
    abort();
    emit disconnected();
  }
  dropSendQueue();
  mp_handshake.reset();
  m_frameSeal.stop();
  // A lingering link stays what it was until its end: the owner, told by
  // disconnected(), still reads a link that was ready for use as one.
  if( !m_isLingering )
    m_isHandshakeCompleted = false;
  m_isAborted = true;
}

bool ConnectionSocket::isLingerDue() const
{
  return m_sentByeReason.has_value() && m_config.closeLingerMsecs > 0 && state() == QAbstractSocket::ConnectedState;
}

void ConnectionSocket::startLinger()
{
  m_isLingering = true;
  m_isAborted = true;
  flush();
  const QString why = m_sentByeReason.has_value() ? QStringLiteral( "after our Bye" ) : QStringLiteral( "with %1 bytes unwritten" ).arg( bytesToWrite() );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing toward" << qPrintable( m_networkAddress.toString() ) << qPrintable( why )
                        << "-- write side shut down once it has left, the peer's end awaited at most" << m_config.closeLingerMsecs << "ms";
  connect( this, &QAbstractSocket::disconnected, this, &ConnectionSocket::endLinger, Qt::UniqueConnection );
  connect( this, &QIODevice::bytesWritten, this, &ConnectionSocket::shutDownWriteWhenSent, Qt::UniqueConnection );
  const quint64 linger_generation = ++m_lingerGeneration;
  QTimer::singleShot( m_config.closeLingerMsecs, this, [ this, linger_generation ]()
  {
    if( linger_generation == m_lingerGeneration )
      endLinger();
  } );
  discardIncoming();
  shutDownWriteWhenSent();
}

void ConnectionSocket::shutDownWriteWhenSent()
{
  if( !m_isLingering || m_isWriteShutDown || bytesToWrite() > 0 )
    return;
  m_isWriteShutDown = true;
  const qintptr descriptor = socketDescriptor();
  if( descriptor < 0 )
    return;
  // Qt has no half-close: the FIN goes after every byte written, and the
  // peer reads our last frame before it, whatever we leave unread.
#if defined( Q_OS_WIN )
  ::shutdown( static_cast<SOCKET>( descriptor ), SD_SEND );
#else
  ::shutdown( static_cast<int>( descriptor ), SHUT_WR );
#endif
}

void ConnectionSocket::discardIncoming()
{
  // Read to be thrown away: never kept, so a peer that keeps sending costs
  // the linger's timer, not memory; and nothing unread is left to make the
  // close a reset that would take our last frame with it.
  while( bytesAvailable() > 0 )
    skip( bytesAvailable() );
}

ConnectionSocket::~ConnectionSocket()
{
  // QAbstractSocket's own destructor closes and emits: never into this half-destroyed object.
  disconnect( this, nullptr, this, nullptr );
}

void ConnectionSocket::endLinger()
{
  if( !m_isLingering )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "close toward" << qPrintable( m_networkAddress.toString() ) << "done --"
                        << ( state() == QAbstractSocket::UnconnectedState ? "the peer's end came" : "the linger ran out" );
  m_isLingering = false;
  ++m_lingerGeneration;
  disconnect( this, &QAbstractSocket::disconnected, this, &ConnectionSocket::endLinger );
  disconnect( this, &QIODevice::bytesWritten, this, &ConnectionSocket::shutDownWriteWhenSent );
  discardIncoming();
  abort();
  m_isHandshakeCompleted = false;
  emit lingerEnded();
}

void ConnectionSocket::flushAll()
{
  onReadyRead();
  flush();
}

void ConnectionSocket::setNetworkStats( NetworkStats* p_network_stats ) noexcept
{
  mp_networkStats = p_network_stats;
}

bool ConnectionSocket::sendFrame( const QByteArray& payload, Message::Type frame_type, std::optional<SmartSendClass::Class> send_class_hint )
{
  if( m_isLingering || m_isAborted )
    return false; // the write side is shut, or the link on its way out: the Bye was the last frame
  // The receiving side would discard it (see onReadyRead()); better never to send it. Checked
  // before encryption, so a refused frame never takes a number.
  const qint64 sealed_bytes = payload.size() + ( m_isHandshakeCompleted ? m_frameSeal.encryptionOverhead() : 0 );
  if( sealed_bytes > ( m_isHandshakeCompleted ? FrameLimits::c_maxFrameBytes : FrameLimits::c_maxHandshakeFrameBytes ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing to send a frame of" << sealed_bytes << "bytes to"
                            << qPrintable( m_networkAddress.toString() ) << "-- over FrameLimits";
    return false;
  }

  const bool is_queued = m_isHandshakeCompleted && m_config.linkWriteHighWaterBytes > 0
                         && frame_type != Message::Type::Hello && frame_type != Message::Type::Bye;
  if( !is_queued )
  {
    if( frame_type == Message::Type::Bye )
      writeQueuedAheadOfClose();
    if( !writeFrame( payload, frame_type ) )
      return false;
    flush();
    return true;
  }

  const SmartSendClass::Class send_class = SmartSendClass::classFor( frame_type, send_class_hint );
  const qint64 block_bytes = wireBytesOf( payload );
  // **A peer that does not read is closed, not fed**: what waits for it
  // grows by what it asks for, and its asking keeps the keepalive happy.
  // Bulk is left out -- a transfer's window, refilled only by the peer's
  // acks, bounds its chunks -- so the bound counts what a peer can make us
  // queue, and no honest peer comes near it.
  if( ( send_class == SmartSendClass::Class::Control || send_class == SmartSendClass::Class::Media ) && m_config.linkQueueMaxBytes > 0
      && m_sendQueue.queuedBytes( SmartSendClass::Class::Control ) + m_sendQueue.queuedBytes( SmartSendClass::Class::Media ) + block_bytes > m_config.linkQueueMaxBytes )
  {
    if( !m_isAborted ) // told once: what is sent after it is refused the same way
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << qPrintable( m_networkAddress.toString() ) << "does not read: more than"
                              << m_config.linkQueueMaxBytes << "bytes would wait for it -- closing the link";
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->noteSendQueueOverflow();
      sendBye( LinkByeReason::KeepaliveTimeout );
      emit abortRequest();
    }
    return false;
  }
  // **One Pong owed at a time, the newest**: the peer, not Core, paces them,
  // and one that pings and never reads would otherwise grow this queue for
  // ever (the keepalive counts its reads). Its own Ping timing wants only the
  // newest token back.
  if( frame_type == Message::Type::Pong && send_class == SmartSendClass::Class::Control )
  {
    if( const std::optional<qint64> replaced_bytes = m_sendQueue.replaceWaitingControl( { payload, block_bytes, frame_type, send_class } ) )
    {
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->countSendQueueChange( send_class, 0, block_bytes - *replaced_bytes, m_sendQueue.queuedBytes( send_class ) );
      pumpSendQueue();
      return true;
    }
  }
  m_sendQueue.enqueue( { payload, block_bytes, frame_type, send_class } );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->countSendQueueChange( send_class, 1, block_bytes, m_sendQueue.queuedBytes( send_class ) );

  pumpSendQueue();
  return true;
}

qint64 ConnectionSocket::wireBytesOf( const QByteArray& payload ) const noexcept
{
  return static_cast<qint64>( sizeof( quint32 ) ) + payload.size() + ( m_isHandshakeCompleted ? m_frameSeal.encryptionOverhead() : 0 );
}

bool ConnectionSocket::writeFrame( const QByteArray& payload, Message::Type frame_type )
{
  // Every frame after the handshake is a link frame (the Hellos go before it), queued or not.
  QByteArray sealed = payload;
  if( m_isHandshakeCompleted )
  {
    sealed = m_frameSeal.encrypt( payload );
    if( sealed.isNull() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal a frame for" << qPrintable( m_networkAddress.toString() ) << "-- closing the link";
      scheduleClose();
      return false;
    }
  }

  QByteArray block;
  QDataStream stream( &block, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );
  stream << sealed;

  if( write( block ) != block.size() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "I/O error writing to" << qPrintable( m_networkAddress.toString() );
    return false;
  }

  m_lastWriteTimer.start();

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->countMessageSent( frame_type, block.size() );

  // The one funnel every outgoing frame passes through on its way to the
  // socket, and the last place that still knows what was sent -- see
  // Message::expectsAnAnswer(). **At the write, never at the queuing**:
  // the probe on send times the peer's silence, not our own queue.
  if( Message::expectsAnAnswer( frame_type ) )
    m_keepaliveClock.noteAnswerExpectingWrite();

  return true;
}

void ConnectionSocket::pumpSendQueue()
{
  if( m_isPumping || m_isAborted || m_sendQueue.isEmpty() )
    return;

  m_isPumping = true;
  bool is_written = false;
  while( m_config.linkWriteHighWaterBytes <= 0 || bytesToWrite() < m_config.linkWriteHighWaterBytes )
  {
    std::optional<LinkSendQueue::Entry> entry = m_sendQueue.takeNext();
    if( !entry.has_value() )
      break;

    const qint64 block_bytes = entry->wireBytes;
    if( mp_networkStats != Q_NULLPTR )
    {
      mp_networkStats->countSendQueueChange( entry->sendClass, -1, -block_bytes, m_sendQueue.queuedBytes( entry->sendClass ) );
      mp_networkStats->countSendQueueWritten( entry->sendClass, block_bytes );
    }

    if( !writeFrame( entry->payload, entry->type ) )
      break; // the socket is going; its close drops what is left
    is_written = true;
  }

  if( is_written )
    flush();
  m_isPumping = false;

  // Posted with this socket as its context: destroyed meanwhile, the call is dropped; closed meanwhile, the queue
  // is empty (dropSendQueue()) or m_isAborted is set, and the pump returns at once.
  if( is_written && !m_isRepumpPending && !m_sendQueue.isEmpty() && bytesToWrite() < m_config.linkWriteHighWaterBytes )
  {
    m_isRepumpPending = true;
    QMetaObject::invokeMethod( this, [ this ]()
    {
      m_isRepumpPending = false;
      pumpSendQueue();
    }, Qt::QueuedConnection );
  }
}

void ConnectionSocket::writeQueuedAheadOfClose()
{
  bool is_written = false;
  while( std::optional<LinkSendQueue::Entry> entry = m_sendQueue.takeNextAheadOfBulk() )
  {
    const qint64 block_bytes = entry->wireBytes;
    if( mp_networkStats != Q_NULLPTR )
    {
      mp_networkStats->countSendQueueChange( entry->sendClass, -1, -block_bytes, m_sendQueue.queuedBytes( entry->sendClass ) );
      mp_networkStats->countSendQueueWritten( entry->sendClass, block_bytes );
    }
    if( !writeFrame( entry->payload, entry->type ) )
      break;
    is_written = true;
  }

  if( is_written )
    flush();
}

void ConnectionSocket::dropSendQueue()
{
  if( m_sendQueue.isEmpty() )
    return;

  if( mp_networkStats != Q_NULLPTR )
  {
    for( quint8 index = 0; index < static_cast<quint8>( SmartSendClass::Class::NumClasses ); ++index )
    {
      const auto send_class = static_cast<SmartSendClass::Class>( index );
      mp_networkStats->countSendQueueChange( send_class, -m_sendQueue.queuedFrames( send_class ), -m_sendQueue.queuedBytes( send_class ), 0 );
    }
  }

  const qsizetype dropped = m_sendQueue.clear();
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->countSendQueueDropped( dropped );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropped" << dropped << "queued frames for" << qPrintable( m_networkAddress.toString() )
                       << "with the link";
}

void ConnectionSocket::boundReadBufferUntilHandshake()
{
  // **Deliberately bounded before the handshake, and held so**: Qt buffers
  // whatever the peer streams unless told otherwise, and while a refusal is
  // held nothing is read -- an unauthenticated host would make this node keep
  // all it sends for the whole delay. One handshake frame and its prefix is
  // all a peer may have in flight here; past that the kernel's window closes.
  setReadBufferSize( FrameLimits::c_maxHandshakeFrameBytes + FrameLimits::c_lengthPrefixBytes );
}

void ConnectionSocket::applySocketOptions()
{
  setSocketOption( QAbstractSocket::LowDelayOption, m_config.useLowDelay ? 1 : 0 );
  setSocketOption( QAbstractSocket::KeepAliveOption, m_config.useKeepAlive ? 1 : 0 );
  applyKernelUnsentLowat();
}

void ConnectionSocket::applyKernelUnsentLowat()
{
#if defined( TCP_NOTSENT_LOWAT )
  if( m_config.linkKernelUnsentLowatBytes <= 0 )
    return;

  const qintptr descriptor = socketDescriptor();
  if( descriptor == -1 )
    return;

  const int lowat = static_cast<int>( std::min<qint64>( m_config.linkKernelUnsentLowatBytes, std::numeric_limits<int>::max() ) );
  if( ::setsockopt( static_cast<int>( descriptor ), IPPROTO_TCP, TCP_NOTSENT_LOWAT, &lowat, sizeof( lowat ) ) != 0 )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not set TCP_NOTSENT_LOWAT to" << lowat << "-- the kernel keeps its own";
#endif
}

void ConnectionSocket::sendHello()
{
  // The dialer opens the handshake once connected; its first message is in clear and names the link.
  if( mp_handshake && !m_isHelloSent && sendHandshakeMessage( localHelloPayload() ) )
    m_isHelloSent = true;
}

LinkHelloPayload ConnectionSocket::localHelloPayload() const
{
  HelloIntent intent = localIntent( LinkEncryptionRule::effective( m_config.encryptionPolicy ), m_config.compressionPolicy );
  switch( mp_handshake ? mp_handshake->nextMessageIndex() : 0 )
  {
  case 1: // the dialer's, in clear: the link it names, nothing that ties it to one installation
    intent.linkId = m_linkId;
    break;
  case 2: // the acceptor's, encrypted: the link's echo
    intent.linkId = m_linkId;
    intent.runId = m_config.runId;
    break;
  case 3: // the dialer's, encrypted: where to dial it back
    intent.listenPort = m_localListenPort;
    intent.runId = m_config.runId;
    break;
  default:
    break;
  }
  return LinkHelloPayload( intent );
}

bool ConnectionSocket::sendHandshakeMessage( const LinkHelloPayload& payload )
{
  const QByteArray hello_frame = mp_handshake ? mp_handshake->writeMessage( payload ) : QByteArray();
  if( hello_frame.isEmpty() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to write a handshake message for" << qPrintable( m_networkAddress.toString() );
    emit abortRequest();
    return false;
  }

  QByteArray frame;
  if( m_config.helloSeal.isValid() )
  {
    frame = m_config.helloSeal.seal( localSealRole(), hello_frame );
    if( frame.isEmpty() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal a handshake message for" << qPrintable( m_networkAddress.toString() );
      emit abortRequest();
      return false;
    }
  }
  else if( m_config.requiresHelloSeal() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "has a network password but no key for it -- refusing to send a handshake message to"
                            << qPrintable( m_networkAddress.toString() ) << "in clear";
    emit abortRequest();
    return false;
  }
  else
  {
    frame = hello_frame;
  }

  if( !sendFrame( frame, Message::Type::Hello ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send a handshake message to" << qPrintable( m_networkAddress.toString() );
    emit abortRequest();
    return false;
  }
  return true;
}

void ConnectionSocket::scheduleClose()
{
  // Setting m_isAborted here, synchronously, stops onReadyRead()'s frame
  // loop (and onTickEvent()) from doing anything further with a connection
  // that is already on its way out. The actual teardown is deferred: this
  // can be reached from inside handleFrame(), itself called from inside
  // onReadyRead()'s loop, and closeConnection() calls flushAll(), which
  // calls onReadyRead() again -- closing synchronously here would reenter
  // it while it is still iterating over the same QDataStream.
  m_isAborted = true;
  QMetaObject::invokeMethod( this, &ConnectionSocket::closeConnection, Qt::QueuedConnection );
}

void ConnectionSocket::sendBye( LinkByeReason reason, const QString& text )
{
  if( !m_sentByeReason.has_value() )
    m_sentByeReason = reason;

  Message bye( Message::Type::Bye );
  bye.setData( packLinkBye( reason, text ) );

  QByteArray payload = bye.toByteArray();

  if( m_isHandshakeCompleted )
  {
    // Packed here, encrypted at the write (writeFrame()), after the queued frames it must not overtake.
    payload = m_frameSeal.pack( payload );
    if( payload.isNull() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal BYE for" << qPrintable( m_networkAddress.toString() );
      scheduleClose();
      return;
    }
  }
  else if( m_config.helloSeal.isValid() && !m_isPeerSealOpened )
  {
    // **Sealed only for a peer that showed the password**: anybody may
    // dial and send any bytes, and a Bye sealed for it would be a frame to
    // test password guesses against at home. Until the peer's own frame
    // opened, the Bye is random bytes of a sealed Bye's shape and length --
    // what a peer under another password sees is what it always saw -- and
    // the refusal of a newer seal format is our own version alone.
    payload = reason == LinkByeReason::HelloSealNewer ? HelloSeal::versionNotice() : HelloSeal::decoy( payload.size() );
  }
  else if( m_config.helloSeal.isValid() )
  {
    payload = m_config.helloSeal.seal( localSealRole(), payload );
    if( payload.isEmpty() )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to seal BYE for" << qPrintable( m_networkAddress.toString() );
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

  sendFrame( payload, Message::Type::Bye );
  scheduleClose();
}

void ConnectionSocket::onReadyRead()
{
  if( m_isLingering )
  {
    discardIncoming();
    return;
  }
  if( m_isAborted || m_isHelloRefusalHeld )
    return;

  const KeepaliveClock::ProbeState state_before_read = m_keepaliveClock.probeState();
  m_keepaliveClock.noteRead();
  if( m_keepaliveClock.takeRespondingAgainTransition() )
    emit peerRespondingAgain();
  else if( state_before_read == KeepaliveClock::ProbeState::Armed || state_before_read == KeepaliveClock::ProbeState::Probing )
    emit probeAnswered();

  QDataStream stream( this );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  for( int frames_processed = 0; frames_processed < c_maxFramesPerReadyRead; ++frames_processed )
  {
    // Still skipping an oversized frame: drop what has arrived of it, never buffer it.
    if( m_discardBytesRemaining > 0 )
    {
      m_discardBytesRemaining -= read( std::min( m_discardBytesRemaining, bytesAvailable() ) ).size();
      if( m_discardBytesRemaining > 0 )
        return;
    }

    // The length prefix is checked before the transaction below ever
    // buffers the frame's bytes.
    const std::optional<qint64> length = FrameLimits::announcedLength( peek( FrameLimits::c_lengthPrefixBytes ) );
    if( !length.has_value() )
      return; // not even the length prefix yet
    if( !m_isHandshakeCompleted && *length > FrameLimits::c_maxHandshakeFrameBytes )
    {
      // Nothing that big is a HELLO: the same answer as any other non-HELLO first frame.
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "expected HELLO but received a" << *length << "byte frame from" << qPrintable( m_networkAddress.toString() );
      sendBye( LinkByeReason::HandshakeExpected );
      emit abortRequest();
      return;
    }
    // **On an encrypted link a length past the limit is a broken stream**: an
    // honest peer refuses to send such a frame (sendFrame()), so it is a
    // tamperer's or garbage. Skipping it would discard up to 4 GiB while the
    // keepalive counts the link alive -- deaf, not dead; it goes, as a
    // failed authentication does.
    if( *length > FrameLimits::c_maxFrameBytes && m_isHandshakeCompleted && m_isEncrypted )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a" << *length << "byte frame announced on an encrypted link by"
                              << qPrintable( m_networkAddress.toString() ) << "-- closing the connection";
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->countUndecodableFrame( FrameLimits::c_lengthPrefixBytes );
      sendBye( LinkByeReason::AuthenticationFailed );
      emit abortRequest();
      return;
    }
    if( *length > FrameLimits::c_maxFrameBytes )
    {
      // Skipped on a clear link, not a reason to close: only a wire format
      // version mismatch is (see handleFrame()). The prefix goes now, the
      // bytes as they arrive.
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a" << *length << "byte frame from" << qPrintable( m_networkAddress.toString() )
                              << "-- over FrameLimits::c_maxFrameBytes, keeping the connection open";
      read( FrameLimits::c_lengthPrefixBytes );
      m_discardBytesRemaining = *length;
      continue;
    }

    stream.startTransaction();
    QByteArray frame;
    stream >> frame;

    if( !stream.commitTransaction() )
      return; // not enough bytes yet, wait for more

    handleFrame( frame );

    if( m_isAborted || m_isHelloRefusalHeld )
      return;
  }

  // Hit the batch cap but there is still buffered data: yield to the event
  // loop instead of continuing to hog this thread, and resume draining on
  // the next iteration -- readyRead() itself won't fire again for data that
  // already arrived, so this has to be requeued explicitly.
  if( bytesAvailable() > 0 )
    QMetaObject::invokeMethod( this, &ConnectionSocket::onReadyRead, Qt::QueuedConnection );
}

void ConnectionSocket::handleFrame( const QByteArray& frame )
{
  // What this frame occupied on the socket: its own bytes plus the length
  // prefix onReadyRead() already consumed -- the same accounting sendFrame()
  // does for the other direction, so the two sides' numbers are comparable.
  const qint64 wire_bytes = frame.size() + FrameLimits::c_lengthPrefixBytes;

  if( !m_isHandshakeCompleted )
  {
    QByteArray hello_bytes;

    if( m_config.helloSeal.isValid() )
    {
      // An acceptor that does not read our seal's format answers our Hello
      // with its own version alone: the refusal a newer seal gets.
      if( const std::optional<quint8> version = HelloSeal::noticedVersion( frame ); version.has_value() && !m_isServerSocket )
      {
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << qPrintable( m_networkAddress.toString() ) << "does not read our HELLO's seal format"
                                << static_cast<int>( HelloSeal::c_formatVersion ) << "-- its own is" << static_cast<int>( *version ) << "(unauthenticated): a newer BeeBEEP on one side, or another password";
        emit byeReceived( LinkByeReason::HelloSealNewer, QString() );
        scheduleClose();
        return;
      }
      const HelloSeal::OpenResult result = m_config.helloSeal.open( HelloSeal::peerOf( localSealRole() ), frame, hello_bytes );
      if( result != HelloSeal::OpenResult::Opened )
      {
        if( mp_networkStats != Q_NULLPTR )
          mp_networkStats->countUndecodableFrame( wire_bytes );
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not open the HELLO from" << qPrintable( m_networkAddress.toString() )
                                << "--" << HelloSeal::describe( result );
        // Only one result is told apart: a format above ours may be a newer
        // BeeBEEP, whose user must not be sent to check a right password.
        const LinkByeReason reason = result == HelloSeal::OpenResult::NewerVersion ? LinkByeReason::HelloSealNewer : LinkByeReason::NetworkPasswordMismatch;
        if( m_isServerSocket )
          emit helloNotOpened(); // the owner may set a delay for this very refusal
        if( m_isServerSocket && m_helloRefusalDelayMsecs > 0 )
        {
          // **Held, not sent**: a host that keeps knocking waits for each
          // answer, and the handshake slot it holds meanwhile is what bounds
          // its rate. Nothing more is read until then.
          m_isHelloRefusalHeld = true;
          QTimer::singleShot( m_helloRefusalDelayMsecs, this, [ this, reason ]()
          {
            if( m_isAborted || !isConnected() )
              return; // closed meanwhile: the handshake's own timeout, or the owner
            sendBye( reason );
            emit abortRequest();
          } );
          return;
        }
        sendBye( reason );
        emit abortRequest();
        return;
      }
      m_isPeerSealOpened = true;
    }
    else if( m_config.requiresHelloSeal() )
    {
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->countUndecodableFrame( wire_bytes );
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "has a network password but no key for it -- refusing the HELLO from"
                              << qPrintable( m_networkAddress.toString() );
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
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->countUndecodableFrame( wire_bytes );
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "expected HELLO but received something else from" << qPrintable( m_networkAddress.toString() );
      sendBye( LinkByeReason::HandshakeExpected );
      emit abortRequest();
      return;
    }

    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->countMessageReceived( hello.type(), wire_bytes );

    if( hello.type() == Message::Type::Bye )
    {
      QString text;
      const LinkByeReason reason = unpackLinkBye( hello.data(), &text );
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received a Bye from" << qPrintable( m_networkAddress.toString() ) << "--" << linkByeReasonName( reason )
                           << ( text.isEmpty() ? QString() : QStringLiteral( ": " ) + text );
      emit byeReceived( reason, text );
      scheduleClose();
      return;
    }

    processHello( hello, hello_bytes );
    return;
  }

  LinkFrameSeal::Failure failure = LinkFrameSeal::Failure::None;
  const QByteArray payload = m_frameSeal.open( frame, &failure );
  if( failure == LinkFrameSeal::Failure::Authentication )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->countUndecodableFrame( wire_bytes );
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "authentication failed for a frame from" << qPrintable( m_networkAddress.toString() );
    sendBye( LinkByeReason::AuthenticationFailed );
    emit abortRequest();
    return;
  }
  if( failure == LinkFrameSeal::Failure::Unpack )
  {
    // An encoding this build does not read, or a stream past the bound: that frame alone. Warned once per link -- a peer must never flood the log.
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->countUndecodableFrame( wire_bytes );
    if( !m_hasWarnedUnpack )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame from" << qPrintable( m_networkAddress.toString() )
                              << "that does not unpack (an encoding this build does not read, or past FrameLimits::c_maxUncompressedBytes) -- keeping the connection open; further ones at debug level";
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame from" << qPrintable( m_networkAddress.toString() ) << "that does not unpack";
    m_hasWarnedUnpack = true;
    return;
  }

  bool ok = false;
  Message::DecodeError decode_error = Message::DecodeError::None;
  qint32 raw_type_value = 0;
  const Message message = Message::fromByteArray( payload, &ok, &decode_error, &raw_type_value );

  if( !ok )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->countUndecodableFrame( wire_bytes );

    // No decode failure closes the connection: not even a version below
    // the floor, so that no single byte of a frame can take a link
    // down -- on an unencrypted link a tamperer rewriting it could
    // reset the TCP connection anyway, on an encrypted one a changed
    // byte already failed the GCM tag above. See DecodeError.
    if( decode_error == Message::DecodeError::VersionBelowFloor )
    {
      if( mp_networkStats != Q_NULLPTR )
        mp_networkStats->countFrameBelowOldestVersion();
      if( !std::exchange( m_hasWarnedUndecodable, true ) )
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame below the oldest readable network format from"
                                << qPrintable( m_networkAddress.toString() ) << "-- keeping the connection open; further undecodable ones at debug level";
      else
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a frame below the oldest readable network format from" << qPrintable( m_networkAddress.toString() );
      return;
    }

    if( decode_error == Message::DecodeError::TypeOutOfRange )
    {
      // Debug here: Core counts every one and logs once per (peer, type).
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received an unrecognized message type" << raw_type_value
                            << "from" << qPrintable( m_networkAddress.toString() );
      emit unsupportedMessageTypeReceived( raw_type_value );
      return;
    }

    if( !std::exchange( m_hasWarnedUndecodable, true ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discarding a malformed frame from" << qPrintable( m_networkAddress.toString() )
                              << "-- keeping the connection open; further undecodable ones at debug level";
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discarding a malformed frame from" << qPrintable( m_networkAddress.toString() );
    return;
  }

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->countMessageReceived( message.type(), wire_bytes );

  switch( message.type() )
  {
  case Message::Type::Bye:
  {
    QString text;
    const LinkByeReason reason = unpackLinkBye( message.data(), &text );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "received a Bye from" << qPrintable( m_networkAddress.toString() ) << "--" << linkByeReasonName( reason )
                         << ( text.isEmpty() ? QString() : QStringLiteral( ": " ) + text );
    emit byeReceived( reason, text );
    scheduleClose();
    return;
  }
  case Message::Type::Ping:
  {
    const bool adopted_pace_in_doubt = isTheAdoptedPaceInDoubt(); // before our Pong restarts m_lastWriteTimer
    // The token goes back unchanged -- the peer times its own Ping -- with
    // our own keepalive interval appended: the pinging side adopts the
    // slower of the two paces on this link. A Ping with no token (not
    // ours) is echoed as it came.
    quint32 token = 0;
    const QByteArray pong_payload = PingPong::unpackPingToken( message.data(), token )
        ? PingPong::packPong( token, static_cast<quint32>( std::clamp<qint64>( ownIntervalMsecs(), 0, std::numeric_limits<quint32>::max() ) ) )
        : message.data();
    if( !sendData( Message( Message::Type::Pong, pong_payload ).toByteArray() ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PONG to" << qPrintable( m_networkAddress.toString() );
    if( adopted_pace_in_doubt )
      sendPing(); // its Pong carries the peer's pace as it is now
    return;
  }
  case Message::Type::Pong:
    // activityIdleMsecs() was already reset by onReadyRead(); what is left
    // is timing the Ping it answers.
    onPongReceived( message.data() );
    return;
  default:
    emit messageReceived( message );
    return;
  }
}

void ConnectionSocket::processHello( const Message& hello, const QByteArray& hello_frame )
{
  Q_UNUSED( hello ) // handleFrame() decoded it to tell a Hello from a Bye; the handshake reads the frame whole, its header bound
  if( !mp_handshake )
  {
    sendBye( LinkByeReason::HelloMalformed );
    emit abortRequest();
    return;
  }

  const int message_index = mp_handshake->nextMessageIndex();
  LinkHandshake::Refusal refusal = LinkHandshake::Refusal::None;
  const LinkHelloPayload peer_payload = mp_handshake->readMessage( hello_frame, &refusal );
  if( refusal != LinkHandshake::Refusal::None )
  {
    // An older build's two-Hello form, another transport's pattern, a message out of turn, or one changed on the way:
    // never a downgrade, always this Bye.
    const LinkByeReason reason = refusal == LinkHandshake::Refusal::DoesNotOpen ? LinkByeReason::KeyExchangeFailed : LinkByeReason::HelloMalformed;
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses handshake message" << message_index << "from" << qPrintable( m_networkAddress.toString() )
                            << "--" << linkByeReasonName( reason );
    sendBye( reason );
    emit abortRequest();
    return;
  }
  const HelloIntent& peer_intent = peer_payload.intent();

  switch( message_index )
  {
  case 1: // the acceptor reads the dialer's opening: the link it names, its wishes
    if( peer_intent.linkId == 0 )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received a handshake from" << qPrintable( m_networkAddress.toString() ) << "naming no link";
      sendBye( LinkByeReason::InvalidLinkId );
      emit abortRequest();
      return;
    }
    if( !negotiate( peer_intent ) )
      return;
    m_linkId = peer_intent.linkId;
    if( sendHandshakeMessage( localHelloPayload() ) )
      m_isHelloSent = true;
    return;
  case 2: // the dialer reads the acceptor's answer: the echo, its wishes and run id, its static key proven
    if( peer_intent.linkId != m_linkId )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "received a handshake answer with link id" << peer_intent.linkId << "from"
                              << qPrintable( m_networkAddress.toString() ) << "-- not the link id this side sent";
      sendBye( LinkByeReason::InvalidLinkId );
      emit abortRequest();
      return;
    }
    if( !negotiate( peer_intent ) )
      return;
    m_peerRunId = peer_intent.runId;
    if( !sendHandshakeMessage( localHelloPayload() ) )
      return;
    completeHandshake();
    return;
  case 3: // the acceptor reads the dialer's last: its static key proven, its listen port and run id
    // An inbound connection's port is the peer's ephemeral source port: the
    // host stays the socket's own, unspoofable; only the port is replaced by
    // the one the peer listens on.
    if( peer_intent.listenPort != 0 )
      m_networkAddress.setHostPort( peer_intent.listenPort );
    m_peerRunId = peer_intent.runId;
    completeHandshake();
    return;
  default:
    sendBye( LinkByeReason::HelloMalformed );
    emit abortRequest();
    return;
  }
}

bool ConnectionSocket::negotiate( const HelloIntent& peer_intent )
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
  if( encryption_ok && compression_ok )
    return true;

  const LinkByeReason reason = !encryption_ok ? LinkByeReason::EncryptionPolicyIncompatible : LinkByeReason::CompressionPolicyIncompatible;
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "closes the link with" << qPrintable( m_networkAddress.toString() ) << "--" << linkByeReasonName( reason );
  // Said beside the code, for the peer's log: the one refusal every older build may meet.
  sendBye( reason, !encryption_ok && encryption_policy == EncryptionPolicy::Required ? QStringLiteral( "this BeeBEEP requires encryption" ) : QString() );
  emit abortRequest();
  return false;
}

void ConnectionSocket::completeHandshake()
{
  QByteArray dialer_to_acceptor;
  QByteArray acceptor_to_dialer;
  if( !mp_handshake || !mp_handshake->isComplete() || !mp_handshake->finish( dialer_to_acceptor, acceptor_to_dialer, m_linkConfirmationKey ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "key exchange failed with" << qPrintable( m_networkAddress.toString() );
    sendBye( LinkByeReason::KeyExchangeFailed );
    emit abortRequest();
    return;
  }

  const bool is_dialer = !isServerSocket();
  m_frameSeal.start( m_isCompressed, m_isEncrypted,
                     is_dialer ? dialer_to_acceptor : acceptor_to_dialer,
                     is_dialer ? acceptor_to_dialer : dialer_to_acceptor );
  SecretBytes::wipe( dialer_to_acceptor );
  SecretBytes::wipe( acceptor_to_dialer );
  m_peerStaticKey = mp_handshake->remoteStaticKey();
  mp_handshake.reset();
  m_checkConnectionTimeout = false;
  m_isHandshakeCompleted = true;
  // **Deliberately bounded after the handshake too**: unbounded, Qt reads all
  // the kernel holds whatever this thread has handled, and what a peer
  // streams piles up here. One frame of the largest size and its prefix
  // always fit; past that the kernel's window closes on the sender.
  setReadBufferSize( FrameLimits::c_maxFrameBytes + FrameLimits::c_lengthPrefixBytes );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "handshake completed with" << qPrintable( m_networkAddress.toString() )
           << "encrypted:" << m_isEncrypted << "compressed:" << m_isCompressed << "link id:" << m_linkId;

  emit handshakeCompleted();
}

bool ConnectionSocket::sendData( const QByteArray& data, std::optional<SmartSendClass::Class> send_class_hint )
{
  if( !m_isHandshakeCompleted )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot send data before the handshake has completed";
    return false;
  }

  // Packed now, encrypted at the write: the queue may hand frames out in
  // another order than this, and each frame's nonce is its write number.
  const QByteArray payload = m_frameSeal.pack( data );
  if( payload.isNull() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing to seal a message of" << data.size() << "bytes for" << qPrintable( m_networkAddress.toString() )
                            << "-- the seal is stopped, or the bytes are past FrameLimits::c_maxUncompressedBytes";
    return false;
  }

  // The type is read back from the caller's own plaintext bytes: by this
  // point payload may be compressed, and only sendData()'s caller ever
  // knew what it was sending.
  return sendFrame( payload, Message::peekType( data ), send_class_hint );
}

int ConnectionSocket::activityIdleMsecs() const
{
  if( m_isAborted )
    return 0;

  // **What the peer said, never what we wrote**, on a monotonic
  // clock -- see KeepaliveClock.
  const qint64 bounded_msecs = qBound( qint64{ 0 }, m_keepaliveClock.msecsSinceLastRead(), qint64{ std::numeric_limits<int>::max() } );
  return static_cast<int>( bounded_msecs );
}

bool ConnectionSocket::checkConnectionTimeout( int ticks )
{
  if( ticks < m_config.tickIntervalConnectionTimeout )
    return false;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection timeout for" << qPrintable( m_networkAddress.toString() ) << "after" << ticks << "ticks";

  // Recorded before the close below changes the state it reads. A dial
  // that already failed (refused, unreachable) is neither: it sits
  // unconnected until this timer, and its socket error says how it ended.
  if( state() == QAbstractSocket::HostLookupState || state() == QAbstractSocket::ConnectingState )
    m_timedOutConnecting = true;
  else if( state() == QAbstractSocket::ConnectedState )
    m_timedOutHandshaking = true;

  disconnectFromHost();
  emit disconnected();
  return true;
}

bool ConnectionSocket::sendPing()
{
  const quint32 token = QRandomGenerator::global()->generate();
  if( !sendData( Message( Message::Type::Ping, PingPong::packPingToken( token ) ).toByteArray() ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to send PING to" << qPrintable( m_networkAddress.toString() );
    return false; // the write never happened, so nothing is being waited for
  }

  m_keepaliveClock.notePingSent();
  m_outstandingPingToken = token;
  m_isPingOutstanding = true;
  m_pingSentTimer.start();
  return true;
}

qint64 ConnectionSocket::msecsSinceUnansweredWrite() const noexcept
{
  return m_keepaliveClock.msecsSinceUnansweredWrite();
}

KeepaliveClock::ProbeState ConnectionSocket::keepaliveProbeState() const noexcept
{
  return m_keepaliveClock.probeState();
}

void ConnectionSocket::restartProbe() noexcept
{
  m_keepaliveClock.restartProbe();
}

void ConnectionSocket::probeRtt()
{
  if( m_isAborted || !m_isHandshakeCompleted )
    return;
  sendPing();
}

void ConnectionSocket::probeNow()
{
  if( m_isAborted || !m_isHandshakeCompleted )
    return;
  sendPing();
  m_isProbeWithoutOwnWrite = true;
  emit probePingSent();
  m_isProbeWithoutOwnWrite = false;
}

bool ConnectionSocket::probeOnSilence()
{
  if( m_isAborted || !m_isHandshakeCompleted )
    return false;

  // **A question already running is left to run**: a write of ours armed
  // the probe on send, whose judgment and hint must stay its own, or a
  // Ping is already out. Only the unstretched dead clock is started, if
  // nothing started it yet -- the state is not Idle, so
  // noteAnswerExpectingWrite() moves nothing else.
  if( m_keepaliveClock.probeState() != KeepaliveClock::ProbeState::Idle )
  {
    m_keepaliveClock.noteAnswerExpectingWrite();
    return false;
  }

  // The Ping first, then the question: the Ping moves the probe to Probing
  // (2 s to "not responding"), the question starts the unstretched dead
  // clock (checkPongTimeout()'s second one) -- and a Ping that could not be
  // written starts neither. Only a read undoes either.
  if( !sendPing() )
    return false;
  m_keepaliveClock.noteAnswerExpectingWrite();
  m_isProbeWithoutOwnWrite = true;
  emit probePingSent();
  m_isProbeWithoutOwnWrite = false;
  return true;
}

void ConnectionSocket::onPongReceived( const QByteArray& payload )
{
  if( !m_isPingOutstanding )
    return; // unsolicited, or an answer to a Ping a later one superseded

  quint32 token = 0;
  quint32 interval_hint_msecs = 0;
  if( !PingPong::unpackPong( payload, token, interval_hint_msecs ) || token != m_outstandingPingToken )
    return; // no token, or the answer to an earlier Ping: its timing no longer says anything

  // The responder's pace: remembered for this link until the next Pong says
  // otherwise -- a Pong saying 0 (a peer back at its base pace) restores our
  // own at the next tick. A peer that pings us sooner than
  // that pace is asked again (isTheAdoptedPaceInDoubt()).
  m_adoptedIntervalMsecs = interval_hint_msecs;

  m_isPingOutstanding = false;
  emit rttMeasured( static_cast<int>( std::min<qint64>( m_pingSentTimer.elapsed(), std::numeric_limits<int>::max() ) ) );
}

bool ConnectionSocket::isTheAdoptedPaceInDoubt() const noexcept
{
  // An idle keepalive Ping comes only after the peer's own threshold of
  // silence *from us*, so one arriving sooner than the adopted pace after
  // our last write says the peer may run faster now. May: an RTT probe or
  // a probe on send is a Ping sent before any threshold -- hence a question
  // (our own Ping), never a verdict, and at most one per adopted interval.
  if( m_adoptedIntervalMsecs == 0 || !m_lastWriteTimer.isValid() )
    return false;
  const qint64 adopted = adoptedIntervalMsecs();
  if( m_lastWriteTimer.elapsed() >= adopted )
    return false;
  return !m_pingSentTimer.isValid() || m_pingSentTimer.elapsed() >= adopted;
}

void ConnectionSocket::setKeepaliveSchedule( const KeepaliveSchedule& schedule ) noexcept
{
  m_keepaliveSchedule = schedule;
}

void ConnectionSocket::setHeardInBroadcast( bool is_heard ) noexcept
{
  if( m_isHeardInBroadcast && !is_heard )
    m_heardPaceEndedTimer.start();
  else if( is_heard )
    m_heardPaceEndedTimer.invalidate();
  m_isHeardInBroadcast = is_heard;
}

qint64 ConnectionSocket::ownIntervalMsecs() const noexcept
{
  return m_keepaliveSchedule.callerPingIdleMsecs( m_config.pingIdleMsecs );
}

qint64 ConnectionSocket::adoptedIntervalMsecs() const noexcept
{
  const qint64 clamp = m_keepaliveSchedule.maxAdoptedIntervalMsecs( m_config.maxAdoptedIntervalMsecs );
  return std::min<qint64>( m_adoptedIntervalMsecs, clamp );
}

qint64 ConnectionSocket::effectiveIntervalMsecs() const noexcept
{
  return std::max( ownIntervalMsecs(), adoptedIntervalMsecs() );
}

qint64 ConnectionSocket::idleIntervalMsecs() const noexcept
{
  const qint64 formula = effectiveIntervalMsecs();
  if( !m_isHeardInBroadcast )
    return formula;
  return std::max( formula, m_keepaliveSchedule.heardPingIdleMsecs() );
}

qint64 ConnectionSocket::pingIdleThresholdMsecs() const noexcept
{
  // The roles' gap is added to whichever pace the link runs at, own,
  // adopted or heard: a callee that learned a hub's 48 s from a Pong pings
  // after 50 s, still after the hub, and one that hears its caller in
  // broadcast after 62 s.
  const qint64 interval = idleIntervalMsecs();
  if( !m_isServerSocket )
    return interval;

  const qint64 own_callee = m_keepaliveSchedule.calleePingIdleMsecs( m_config.pingIdleMsecs, m_config.calleePingIdleMsecs );
  return std::max( own_callee, interval + ( own_callee - ownIntervalMsecs() ) );
}

qint64 ConnectionSocket::pingRetryMsecs() const noexcept
{
  return KeepaliveSchedule::scaled( m_config.pingIdleMsecs, idleIntervalMsecs(), m_config.pingRetryIntervalMsecs );
}

bool ConnectionSocket::checkPongTimeout()
{
  // **Two dead clocks**: the idle one stretches with the keepalive
  // budget -- a power cut nobody is writing to may take up to 4.2 x the
  // interval to be seen -- but a link that has read nothing for
  // pongTimeoutMsecs *after a write that expected an answer* dies at that
  // unstretched number, so whoever writes to a frozen peer never waits for
  // the budget. At the heard pace the idle one reaches 4.2 x 60 s: the
  // peer's Announces are its liveness signal there, and the probe on
  // silence (probeOnSilence()) puts it on the second clock.
  const qint64 idle_dead_msecs = KeepaliveSchedule::scaled( m_config.pingIdleMsecs, idleIntervalMsecs(), m_config.pongTimeoutMsecs );
  const qint64 since_unanswered_write = m_keepaliveClock.msecsSinceUnansweredWrite();
  // The heard pace ended (setHeardInBroadcast()): the silence it allowed is
  // not the formula's to condemn -- idle counts from that moment at most.
  qint64 idle_msecs = activityIdleMsecs();
  if( m_heardPaceEndedTimer.isValid() )
    idle_msecs = std::min( idle_msecs, m_heardPaceEndedTimer.elapsed() );
  const bool idle_dead = idle_msecs >= idle_dead_msecs;
  const bool written_dead = since_unanswered_write >= m_config.pongTimeoutMsecs;
  if( !idle_dead && !written_dead )
    return false;

  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "no activity from" << qPrintable( m_networkAddress.toString() )
                          << "for" << activityIdleMsecs() << "ms"
                          << ( idle_dead ? "(idle dead time" : "(unanswered write for" ) << ( idle_dead ? idle_dead_msecs : m_config.pongTimeoutMsecs )
                          << "ms) -- treating the connection as dead";
  m_keepaliveGaveUp = true;
  sendBye( LinkByeReason::KeepaliveTimeout );
  emit abortRequest();
  return true;
}

void ConnectionSocket::onTickEvent()
{
  if( m_isAborted )
    return;

  m_tickCounter++;

  if( m_checkConnectionTimeout && checkConnectionTimeout( m_tickCounter ) )
    return;

  if( isConnecting() )
    return;

  if( !m_isHandshakeCompleted )
    return;

  // One clock drives both decisions, and it counts only what the peer
  // said (KeepaliveClock): dead past pongTimeoutMsecs of silence from it,
  // whatever we sent or wrote in the meantime.
  if( checkPongTimeout() )
    return;

  // The probe on send: a message the peer owes an answer to, followed by
  // probeSilenceMsecs of silence, asks at once instead of waiting for
  // pingIdleMsecs -- **and never for the stretched Ping retry either**:
  // it returns here, before the retry check below, so an idle Ping one
  // second before a write cannot hold the probe back -- and
  // probeSilenceMsecs later, still unanswered, the peer is reported as
  // not responding. **Reported, not closed**: the link dies at
  // pongTimeoutMsecs as it always did, and this only says so earlier.
  if( m_keepaliveClock.probePingIsDue( m_config.probeSilenceMsecs ) )
  {
    sendPing();
    emit probePingSent();
    return;
  }

  if( m_keepaliveClock.takeNotRespondingTransition( m_config.probeSilenceMsecs ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( m_networkAddress.toString() )
                          << "has not answered for" << m_keepaliveClock.msecsSinceLastRead() << "ms -- reporting it as not responding";
    emit peerNotResponding();
  }

  // The roles and the stretch: the caller's threshold or the callee's,
  // whichever side this is, at this tick's load (setKeepaliveSchedule()).
  if( activityIdleMsecs() < pingIdleThresholdMsecs() )
    return;

  // Retried at most once per pingRetryIntervalMsecs for as long as the
  // silence continues -- mainly to keep a NAT/firewall mapping alive
  // during a long quiet stretch, not a reliability mechanism (see class
  // comment). m_pingSentTimer, not a QDateTime: it is started by the
  // Ping that went out and is monotonic, so a clock change can neither
  // suppress a retry for an hour nor let one through every tick.
  //
  // **Only while that Ping is unanswered**: once anything has been read
  // after it, the silence it was retrying into is over, and the next
  // Ping is the next *idle* one, due at the idle threshold alone. Gating
  // it on the retry too held the dialer back for 7 s x f after every
  // answered Ping -- longer than the accepting side's 5 s x f + 2 s --
  // so the accepting side pinged first and the roles fell apart. **Read
  // from the probe state, never by comparing the two ages**: on a fast
  // link the Pong lands in the same millisecond as the Ping, and "read
  // after" compares equal to "read before"
  // (KeepaliveClock::probePingIsDue() has the same trap). A Ping puts
  // the clock in Probing, and only a read takes it out.
  const KeepaliveClock::ProbeState probe_state = m_keepaliveClock.probeState();
  const bool previous_ping_unanswered = m_pingSentTimer.isValid()
      && ( probe_state == KeepaliveClock::ProbeState::Probing || probe_state == KeepaliveClock::ProbeState::NotResponding );
  if( previous_ping_unanswered && m_pingSentTimer.elapsed() < pingRetryMsecs() )
    return;

  sendPing();
}
