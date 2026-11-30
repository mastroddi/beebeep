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

#include "UdpLiveChannel.h"
#include "LiveChannelFrameReceiver.h"
#include "LiveChannelReceiveKey.h"
#include "Log.h"
#include "PluginSessionControlPayload.h"
#include "ThreadHandOff.h"

#include <QThread>

#include <algorithm>

namespace
{
/** How many endpoints a peer may list: PluginSessionControlPayload's own decode bound. */
constexpr int c_maxEndpoints = 16;

/** @brief The direction the other side of a pair seals in. */
LiveChannelFrame::Direction oppositeOf( LiveChannelFrame::Direction direction )
{
  return direction == LiveChannelFrame::Direction::FromInviter ? LiveChannelFrame::Direction::ToInviter : LiveChannelFrame::Direction::FromInviter;
}
} // anonymous namespace

UdpLiveChannel::UdpLiveChannel( const QUuid& session_id, bool local_is_inviter, const Settings& settings,
                                std::unique_ptr<LiveChannelTransportInterface> transport, NetworkStats* network_stats, QThread* worker_thread, QObject* parent )
 : QObject( parent ),
   m_sessionId( session_id ),
   m_localIsInviter( local_is_inviter ),
   m_settings( settings ),
   mp_worker( nullptr ),
   m_keySource( LiveChannelSendKey::systemKeySource() )
{
  setObjectName( QStringLiteral( "UdpLiveChannel" ) );
  // The socket's QObject (the real adapter is one) goes with the worker: it is used only from that thread.
  QObject* transport_object = dynamic_cast<QObject*>( transport.get() );
  mp_worker = new UdpLiveChannelWorker( session_id, local_is_inviter, settings, std::move( transport ), network_stats, m_receiverSlot );
  if( worker_thread != nullptr && worker_thread != thread() )
  {
    mp_worker->moveToThread( worker_thread );
    if( transport_object != nullptr && transport_object->parent() == nullptr )
      transport_object->moveToThread( worker_thread );
  }
  // The worker posts what it decided and received here: queued when it has a thread of its own, direct in the inline mode; each
  // one dropped here once the channel is closed, and with this object if it goes first (Qt drops the calls posted to it).
  mp_worker->setChannel( this );
}

UdpLiveChannel::~UdpLiveChannel()
{
  close();
  // Deleted on its own thread, after every call already posted to it: they run first, on the worker they name.
  UdpLiveChannelWorker* worker = mp_worker;
  QThread* worker_thread = worker->thread();
  if( worker_thread == QThread::currentThread() || !worker_thread->isRunning() )
  {
    delete worker;
    return;
  }
  // A blocking call: the way there is the post's mark, the way back this one's.
  const ThreadHandOff::Mark returned;
  QMetaObject::invokeMethod( worker, ThreadHandOff::wrap( [ worker, returned ]()
  {
    delete worker;
    returned.release(); // what the delete did happens before the caller goes on
  } ), Qt::BlockingQueuedConnection );
  returned.acquire();
}

void UdpLiveChannel::setMonotonicClock( std::function<qint64()> now_msecs )
{
  mp_worker->setMonotonicClock( std::move( now_msecs ) ); // before open(): the worker has not run yet
}

void UdpLiveChannel::setMediaClock( std::function<qint64()> media_msecs )
{
  mp_worker->setMediaClock( std::move( media_msecs ) );
}

void UdpLiveChannel::setKeySource( LiveChannelSendKey::KeySource key_source )
{
  m_keySource = std::move( key_source );
}

void UdpLiveChannel::setDirectLinkCheck( std::function<bool( const QUuid& )> direct_link_check )
{
  m_directLinkCheck = std::move( direct_link_check );
}

bool UdpLiveChannel::open()
{
  UdpLiveChannelWorker::Opened opened;
  runAndWait( [ &opened ]( UdpLiveChannelWorker& worker ) { opened = worker.open(); } );
  m_localPort = opened.port;
  m_localEndpoints = opened.endpoints;
  return m_localPort != 0;
}

void UdpLiveChannel::addPeer( const QUuid& participant )
{
  std::erase_if( m_pairs, [ &participant ]( const std::unique_ptr<LiveChannelPairRecord>& pair ) { return pair->participant == participant; } );
  auto pair = std::make_unique<LiveChannelPairRecord>();
  pair->participant = participant;
  pair->generation = ++m_pairGenerations;
  pair->sendKey = mintSendKey();
  if( !pair->sendKey )
  {
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot mint a key with receiver ids of its own for" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                           << ": no pair";
    return;
  }
  pair->receiverId = pair->sendKey->ownReceiverId( 0 ); // a new key, new ids: a flow under the old pair is not linked to the new one
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "pairs with"
                        << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "-- our key" << pair->sendKey->fingerprint().toHex()
                        << ", our receiver id" << pair->receiverId;
  std::shared_ptr<LiveChannelSendKey> send_key = pair->sendKey;
  const quint32 generation = pair->generation;
  m_pairs.push_back( std::move( pair ) );
  {
    QMutexLocker locker( &m_publishedMutex );
    m_publishedPaths.insert( participant, LiveChannelPath::None );
  }
  post( [ participant, send_key, generation ]( UdpLiveChannelWorker& worker ) { worker.addPeer( participant, send_key, generation ); } );
  refreshDirectLinks();
}

bool UdpLiveChannel::hasPeer( const QUuid& participant ) const
{
  return findPair( participant ) != nullptr;
}

bool UdpLiveChannel::hasMaterialFrom( const QUuid& participant ) const
{
  const LiveChannelPairRecord* pair = findPair( participant );
  return pair != nullptr && !pair->receiveFingerprint.isEmpty();
}

void UdpLiveChannel::writeMaterialInto( const QUuid& participant, PluginSessionControlPayload& control ) const
{
  const LiveChannelPairRecord* pair = findPair( participant );
  if( pair == nullptr || m_closed.load() )
    return;
  pair->sendKey->writeMaterialInto( control ); // its key bytes never change after the mint: read here while the worker seals
  control.setLiveChannelReceiverId( pair->receiverId );
  control.setLiveChannelEndpoints( m_localEndpoints );
  control.setLiveChannelFormat( LiveChannelFrame::c_newestFormat );
}

bool UdpLiveChannel::takeMaterial( const QUuid& participant, const PluginSessionControlPayload& control )
{
  LiveChannelPairRecord* pair = findPair( participant );
  if( pair == nullptr || m_closed.load() || control.liveChannelDirectionKey().isEmpty() )
    return false;
  std::shared_ptr<LiveChannelReceiveKey> receive_key =
    LiveChannelReceiveKey::fromMaterial( control.liveChannelDirectionKey(), oppositeOf( pair->sendKey->direction() ), m_settings.replayWindow );
  if( !receive_key )
    return false;
  // The id told beside the secret is the secret's id 0: anything else is material no build of ours writes.
  if( control.liveChannelReceiverId() != receive_key->peerReceiverId( 0 ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refuses the material of" << qPrintable( participant.toString( QUuid::WithoutBraces ) )
                          << ": its receiver id is not its secret's";
    return false;
  }
  const QList<NetworkAddress> endpoints = control.liveChannelEndpoints().mid( 0, c_maxEndpoints );
  if( pair->receiveFingerprint == receive_key->fingerprint() )
  {
    // The same material again (a re-posted Start, a repeated Ack): the windows keep what they saw, the endpoints may be new (a peer that moved).
    post( [ participant, endpoints ]( UdpLiveChannelWorker& worker ) { worker.refreshEndpoints( participant, endpoints ); } );
    return true;
  }
  pair->receiveFingerprint = receive_key->fingerprint();
  const quint8 seal_format = std::clamp( control.liveChannelFormat(), LiveChannelFrame::c_oldestFormat, LiveChannelFrame::c_newestFormat );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "has the material of"
                        << qPrintable( participant.toString( QUuid::WithoutBraces ) ) << "-- its key" << pair->receiveFingerprint.toHex() << ", its receiver id" << control.liveChannelReceiverId()
                        << "," << endpoints.size() << "endpoint(s), format" << seal_format;
  // The key itself goes to the worker, its one owner from now on; Core keeps the fingerprint.
  post( [ participant, receive_key, endpoints, seal_format ]( UdpLiveChannelWorker& worker )
        { worker.installReceiveKey( participant, receive_key, endpoints, seal_format ); } );
  receive_key.reset();
  refreshDirectLinks();
  return true;
}

QList<QUuid> UdpLiveChannel::peers() const
{
  QList<QUuid> participants;
  for( const std::unique_ptr<LiveChannelPairRecord>& pair : m_pairs )
    participants.append( pair->participant );
  return participants;
}

void UdpLiveChannel::onFallbackFrame( const QUuid& from, const QByteArray& frame )
{
  const qint64 received_at = LiveChannelFrameReceiver::nowNsecs();
  refreshDirectLinks();
  post( [ from, frame, received_at ]( UdpLiveChannelWorker& worker ) { worker.onFallbackFrame( from, frame, received_at ); } );
}

void UdpLiveChannel::refreshDirectLinks()
{
  if( m_closed.load() )
    return;
  for( const std::unique_ptr<LiveChannelPairRecord>& pair : m_pairs )
  {
    const bool direct_link = m_directLinkCheck && m_directLinkCheck( pair->participant );
    if( pair->directLinkPushed.has_value() && *pair->directLinkPushed == direct_link )
      continue;
    pair->directLinkPushed = direct_link;
    const QUuid participant = pair->participant;
    post( [ participant, direct_link ]( UdpLiveChannelWorker& worker ) { worker.setDirectLink( participant, direct_link ); } );
  }
}

void UdpLiveChannel::evaluate()
{
  refreshDirectLinks();
  post( []( UdpLiveChannelWorker& worker ) { worker.evaluate(); } );
}

void UdpLiveChannel::close()
{
  if( m_closed.exchange( true ) )
    return;
  m_receiverSlot.close(); // waits for a delivery in progress; no receiver is called after this
  runAndWait( []( UdpLiveChannelWorker& worker ) { worker.close(); } );
  QMutexLocker locker( &m_publishedMutex );
  m_publishedPaths.clear();
}

QJsonObject UdpLiveChannel::toJson() const
{
  QJsonObject json;
  runAndWait( [ &json ]( UdpLiveChannelWorker& worker ) { json = worker.toJson(); } );
  return json;
}

int UdpLiveChannel::maxPayloadBytes() const
{
  return LiveChannelFrame::c_maxPayloadBytes;
}

bool UdpLiveChannel::send( quint8 stream_id, const QByteArray& bytes )
{
  return sendFrom( QUuid(), stream_id, bytes );
}

bool UdpLiveChannel::sendTo( const QUuid& participant, quint8 stream_id, const QByteArray& bytes )
{
  if( participant.isNull() )
    return false;
  return sendFrom( participant, stream_id, bytes );
}

LiveChannelPath UdpLiveChannel::pathTo( const QUuid& participant ) const
{
  QMutexLocker locker( &m_publishedMutex );
  return m_publishedPaths.value( participant, LiveChannelPath::None );
}

bool UdpLiveChannel::setFrameReceiver( LiveChannelFrameReceiver* receiver )
{
  return m_receiverSlot.set( receiver );
}

LiveChannelPairRecord* UdpLiveChannel::findPair( const QUuid& participant ) const
{
  for( const std::unique_ptr<LiveChannelPairRecord>& pair : m_pairs )
  {
    if( pair->participant == participant )
      return pair.get();
  }
  return nullptr;
}

std::shared_ptr<LiveChannelSendKey> UdpLiveChannel::mintSendKey() const
{
  const LiveChannelFrame::Direction direction = m_localIsInviter ? LiveChannelFrame::Direction::FromInviter : LiveChannelFrame::Direction::ToInviter;
  for( int draw = 0; draw < LiveChannelSendKey::c_maxMintDraws; ++draw )
  {
    std::shared_ptr<LiveChannelSendKey> key = LiveChannelSendKey::mint( direction, m_keySource );
    if( !key )
      return nullptr;
    // Our ids are ours to keep unique: none may be another pair's, or a datagram would find the wrong key.
    const auto clashes = [ &key ]( const std::unique_ptr<LiveChannelPairRecord>& pair )
    {
      for( int mine = 0; mine < LiveChannelSecretKeys::c_receiverIdCount; ++mine )
      {
        for( int theirs = 0; theirs < LiveChannelSecretKeys::c_receiverIdCount; ++theirs )
        {
          if( key->ownReceiverId( mine ) == pair->sendKey->ownReceiverId( theirs ) )
            return true;
        }
      }
      return false;
    };
    if( std::ranges::none_of( m_pairs, clashes ) )
      return key;
  }
  return nullptr;
}

bool UdpLiveChannel::onWorkerThread() const
{
  return mp_worker->thread() == QThread::currentThread();
}

void UdpLiveChannel::post( std::function<void( UdpLiveChannelWorker& )> call ) const
{
  UdpLiveChannelWorker* worker = mp_worker;
  if( onWorkerThread() )
  {
    call( *worker );
    return;
  }
  QMetaObject::invokeMethod( worker, ThreadHandOff::wrap( [ worker, call = std::move( call ) ]() { call( *worker ); } ), Qt::QueuedConnection );
}

void UdpLiveChannel::runAndWait( const std::function<void( UdpLiveChannelWorker& )>& call ) const
{
  UdpLiveChannelWorker* worker = mp_worker;
  // A thread already stopped (the host going away) runs nothing: the call is made here, nothing else touches the worker any more.
  if( onWorkerThread() || !worker->thread()->isRunning() )
  {
    call( *worker );
    return;
  }
  // A blocking call: the way there is the post's mark, the way back this one's.
  const ThreadHandOff::Mark returned;
  QMetaObject::invokeMethod( worker, ThreadHandOff::wrap( [ worker, returned, &call ]()
  {
    call( *worker );
    returned.release(); // what the call wrote happens before the waiting caller reads it
  } ), Qt::BlockingQueuedConnection );
  returned.acquire();
}

bool UdpLiveChannel::sendFrom( const QUuid& participant, quint8 stream_id, const QByteArray& bytes )
{
  if( m_closed.load() || stream_id == LiveChannelFrame::c_channelStreamId || bytes.size() > LiveChannelFrame::c_maxPayloadBytes )
    return false;
  const qint64 queued_at = LiveChannelFrameReceiver::nowNsecs();
  if( QThread::currentThread() == thread() )
    refreshDirectLinks(); // on Core's thread the host's check can be asked now
  // On the worker's thread -- the inline mode, or a receiver sending from inside onLiveFrame() -- the worker's own verdict, at once: a
  // synchronous re-entry into the worker from its receive(), safe since sending neither adds nor removes a pair.
  if( onWorkerThread() )
    return mp_worker->send( participant, stream_id, bytes, queued_at );
  bool has_path = false;
  {
    QMutexLocker locker( &m_publishedMutex );
    for( auto it = m_publishedPaths.cbegin(); it != m_publishedPaths.cend(); ++it )
    {
      if( ( participant.isNull() || it.key() == participant ) && it.value() != LiveChannelPath::None )
      {
        has_path = true;
        break;
      }
    }
  }
  if( !has_path )
    return false;
  // The worker's loop serves only this: the handoff is one thread wake-up, the seal and the write happen there.
  post( [ participant, stream_id, bytes, queued_at ]( UdpLiveChannelWorker& worker ) { worker.send( participant, stream_id, bytes, queued_at ); } );
  return true;
}

void UdpLiveChannel::onWorkerPathChanged( const QUuid& participant, LiveChannelPath path, quint32 generation )
{
  if( m_closed.load() )
    return;
  // A path the worker decided for an earlier making of the pair, still queued when it was made again, says nothing about this one.
  const LiveChannelPairRecord* pair = findPair( participant );
  if( pair == nullptr || pair->generation != generation )
    return;
  {
    QMutexLocker locker( &m_publishedMutex );
    m_publishedPaths.insert( participant, path );
  }
  emit pathChanged( participant, path );
}

void UdpLiveChannel::onWorkerFrameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
{
  if( !m_closed.load() )
    emit frameReceived( from, stream_id, sequence, timestamp_msecs, bytes );
}

void UdpLiveChannel::onWorkerFallbackFrame( const QUuid& participant, const QByteArray& frame )
{
  if( !m_closed.load() )
    emit fallbackFrameReady( participant, frame ); // a frame queued before the close never reaches the link after it
}
