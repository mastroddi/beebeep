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

#include "UdpLiveChannelWorker.h"
#include "LiveChannelFrameReceiver.h"
#include "LiveChannelReceiverSlot.h"
#include "Log.h"
#include "NetworkStats.h"
#include "ThreadHandOff.h"
#include "UdpLiveChannel.h"

#include <QDeadlineTimer>
#include <QThread>
#include <QJsonArray>
#include <QTimer>

#include <algorithm>
#include <limits>
#include <tuple>

namespace
{
/** The channel stream's own payload, format 1: version | kind | flags. */
constexpr quint8 c_channelPayloadVersion = 1;
constexpr quint8 c_channelKindProbe = 0;
constexpr quint8 c_probeFlagHearing = 0x01;
constexpr int c_channelPayloadBytes = 3;

/** This side's addresses are read again at most this often: listing a phone's interfaces is not free. */
constexpr qint64 c_localEndpointsReadMsecs = 1000;

/** How many endpoints a peer may list: PluginSessionControlPayload's own decode bound. */
constexpr int c_maxEndpoints = 16;

/** @brief The p-th percentile (0-100) of samples by the nearest rank; -1 when there are none. */
double percentileOf( QList<double> samples, int p )
{
  if( samples.isEmpty() )
    return -1.0;
  std::sort( samples.begin(), samples.end() );
  const qsizetype rank = std::clamp<qsizetype>( ( samples.size() * p + 99 ) / 100 - 1, 0, samples.size() - 1 );
  return samples.at( rank );
}
} // anonymous namespace

UdpLiveChannelWorker::UdpLiveChannelWorker( const QUuid& session_id, bool local_is_inviter, const Settings& settings,
                                            std::unique_ptr<LiveChannelTransportInterface> transport, NetworkStats* network_stats,
                                            LiveChannelReceiverSlot& receiver_slot )
 : QObject( nullptr ),
   m_sessionId( session_id ),
   m_localIsInviter( local_is_inviter ),
   m_settings( settings ),
   m_transport( std::move( transport ) ),
   mp_networkStats( network_stats ),
   m_receiverSlot( receiver_slot ),
   mp_timer( new QTimer( this ) ),
   m_nowMsecs( []() { return QDeadlineTimer::current().deadline(); } ),
   m_mediaMsecs( []() { return QDeadlineTimer::current( Qt::PreciseTimer ).deadline(); } )
{
  setObjectName( QStringLiteral( "UdpLiveChannelWorker" ) );
  mp_timer->setInterval( static_cast<int>( std::max<qint64>( 1, m_settings.timing.probeIntervalMsecs ) ) );
  connect( mp_timer, &QTimer::timeout, this, &UdpLiveChannelWorker::evaluate );
  m_transport->setReceiver( [ this ]( const QByteArray& datagram, const NetworkAddress& from ) { onDatagram( datagram, from ); } );
}

UdpLiveChannelWorker::~UdpLiveChannelWorker()
{
  close();
}

void UdpLiveChannelWorker::setMonotonicClock( std::function<qint64()> now_msecs )
{
  m_nowMsecs = std::move( now_msecs );
}

void UdpLiveChannelWorker::setMediaClock( std::function<qint64()> media_msecs )
{
  m_mediaMsecs = std::move( media_msecs );
}

UdpLiveChannelWorker::Opened UdpLiveChannelWorker::open()
{
  Opened opened;
  m_localPort = m_transport->bind( m_settings.port );
  if( m_localPort == 0 )
    return opened;
  opened.port = m_localPort;
  opened.endpoints = m_transport->localEndpoints( c_maxEndpoints );
  m_localEndpoints = opened.endpoints;
  m_localEndpointsReadAtMsecs = m_nowMsecs();
  mp_timer->start();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "open on UDP port" << m_localPort;
  return opened;
}

void UdpLiveChannelWorker::addPeer( const QUuid& participant, std::shared_ptr<LiveChannelSendKey> send_key, quint32 generation )
{
  LiveChannelPeer* old_peer = findPeer( participant );
  if( old_peer != nullptr )
  {
    m_peerByReceiverId.removeIf( [ old_peer ]( const QHash<quint32, LiveChannelPeer*>::iterator& it ) { return it.value() == old_peer; } );
    std::erase_if( m_peers, [ old_peer ]( const std::unique_ptr<LiveChannelPeer>& peer ) { return peer.get() == old_peer; } );
  }
  auto peer = std::make_unique<LiveChannelPeer>();
  peer->participant = participant;
  peer->generation = generation;
  peer->sendKey = std::move( send_key );
  peer->receiverId = peer->sendKey->ownReceiverId( 0 );
  // Every one of our ids leads here: the channel made them unique among its pairs when it minted the key.
  for( int index = 0; index < LiveChannelSecretKeys::c_receiverIdCount; ++index )
    m_peerByReceiverId.insert( peer->sendKey->ownReceiverId( index ), peer.get() );
  m_peers.push_back( std::move( peer ) );
}

void UdpLiveChannelWorker::installReceiveKey( const QUuid& participant, std::shared_ptr<LiveChannelReceiveKey> receive_key, const QList<NetworkAddress>& endpoints,
                                              quint8 seal_format )
{
  LiveChannelPeer* peer = findPeer( participant );
  if( peer == nullptr || m_closed || !receive_key )
    return;
  // A new key starts the pair over: what was heard under the old one proves nothing about the new one.
  peer->learnedAddress.reset();
  peer->heardAtMsecs = -1;
  peer->peerHearsUsAtMsecs = -1;
  peer->lastSprayAtMsecs = -1;
  peer->lastProbeAtMsecs = -1;
  peer->receiveKey = std::move( receive_key ); // its one owner from now on: Core kept the fingerprint alone
  peer->receiveKeyRetiredSaid = false;
  peer->idIndexByDestination.clear(); // the peer's new ids, from the first again
  peer->nextIdIndex = 1;
  peer->idsSpentSaid = false;
  peer->endpoints = endpoints.mid( 0, c_maxEndpoints );
  peer->sealFormat = seal_format;
  peer->openedAtMsecs = m_nowMsecs();
}

void UdpLiveChannelWorker::refreshEndpoints( const QUuid& participant, const QList<NetworkAddress>& endpoints )
{
  LiveChannelPeer* peer = findPeer( participant );
  if( peer != nullptr && !endpoints.isEmpty() )
    peer->endpoints = endpoints.mid( 0, c_maxEndpoints );
}

void UdpLiveChannelWorker::setDirectLink( const QUuid& participant, bool direct_link )
{
  LiveChannelPeer* peer = findPeer( participant );
  if( peer != nullptr )
    peer->directLink = direct_link;
}

void UdpLiveChannelWorker::onFallbackFrame( const QUuid& from, const QByteArray& frame, qint64 received_at_nsecs )
{
  receive( frame, std::nullopt, from, received_at_nsecs );
}

void UdpLiveChannelWorker::evaluate()
{
  if( m_closed )
    return;
  const qint64 now = m_nowMsecs();
  checkLocalEndpoints( now );
  QList<std::tuple<QUuid, LiveChannelPath, quint32>> changed;
  for( const std::unique_ptr<LiveChannelPeer>& peer : m_peers )
  {
    if( redecide( *peer ) )
      changed.append( { peer->participant, peer->path, peer->generation } );
    const SmartLiveChannelPath::ProbeTarget target = SmartLiveChannelPath::probeTarget( factsOf( *peer ), m_settings.timing, now );
    if( target != SmartLiveChannelPath::ProbeTarget::None )
      sendProbe( *peer, target );
  }
  for( const auto& [ participant, path, generation ] : std::as_const( changed ) )
  {
    if( m_closed )
      return; // a slot ended the session (inline)
    tellChannel( [ participant, path, generation ]( UdpLiveChannel& channel ) { channel.onWorkerPathChanged( participant, path, generation ); } );
  }
}

bool UdpLiveChannelWorker::send( const QUuid& participant, quint8 stream_id, const QByteArray& bytes, qint64 queued_at_nsecs )
{
  if( m_closed || stream_id == LiveChannelFrame::c_channelStreamId || bytes.size() > LiveChannelFrame::c_maxPayloadBytes )
    return false;
  bool reached_someone = false;
  QList<std::pair<QUuid, QByteArray>> fallback_frames;
  for( const std::unique_ptr<LiveChannelPeer>& peer : m_peers )
  {
    if( !participant.isNull() && peer->participant != participant )
      continue;
    QByteArray fallback_frame;
    if( sendToPeer( *peer, stream_id, bytes, &fallback_frame ) )
      reached_someone = true;
    if( !fallback_frame.isEmpty() )
      fallback_frames.append( { peer->participant, fallback_frame } );
  }
  if( reached_someone )
    noteSample( m_sendHandoffUsecs, static_cast<double>( LiveChannelFrameReceiver::nowNsecs() - queued_at_nsecs ) / 1000.0 );
  for( const std::pair<QUuid, QByteArray>& fallback : std::as_const( fallback_frames ) )
  {
    // After the loop over the peers.
    tellChannel( [ participant = fallback.first, frame = fallback.second ]( UdpLiveChannel& channel ) { channel.onWorkerFallbackFrame( participant, frame ); } );
  }
  return reached_someone;
}

void UdpLiveChannelWorker::close()
{
  if( m_closed )
    return;
  m_closed = true;
  mp_timer->stop();
  m_transport->close();
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "closed";
}

QJsonObject UdpLiveChannelWorker::toJson() const
{
  QJsonArray peers;
  for( const std::unique_ptr<LiveChannelPeer>& peer : m_peers )
  {
    QJsonObject json;
    json.insert( QStringLiteral( "userId" ), peer->participant.toString( QUuid::WithoutBraces ) );
    json.insert( QStringLiteral( "path" ), liveChannelPathName( peer->path ) );
    json.insert( QStringLiteral( "address" ), peer->learnedAddress.has_value() ? peer->learnedAddress->toString() : QString() );
    json.insert( QStringLiteral( "endpoints" ), static_cast<int>( peer->endpoints.size() ) );
    json.insert( QStringLiteral( "sendFingerprint" ), QString::fromLatin1( peer->sendKey->fingerprint().toHex() ) );
    json.insert( QStringLiteral( "receiveFingerprint" ), peer->receiveKey ? QString::fromLatin1( peer->receiveKey->fingerprint().toHex() ) : QString() );
    json.insert( QStringLiteral( "receiverId" ), static_cast<qint64>( peer->receiverId ) );
    json.insert( QStringLiteral( "peerReceiverId" ), peer->receiveKey ? static_cast<qint64>( peer->receiveKey->peerReceiverId( 0 ) ) : 0 );
    json.insert( QStringLiteral( "pathIds" ), static_cast<qint64>( peer->idIndexByDestination.size() ) );
    json.insert( QStringLiteral( "format" ), peer->sealFormat );
    json.insert( QStringLiteral( "sent" ), static_cast<qint64>( peer->sent ) );
    json.insert( QStringLiteral( "fallbackSent" ), static_cast<qint64>( peer->fallbackSent ) );
    json.insert( QStringLiteral( "notSent" ), static_cast<qint64>( peer->notSent ) );
    json.insert( QStringLiteral( "received" ), static_cast<qint64>( peer->received ) );
    json.insert( QStringLiteral( "fallbackReceived" ), static_cast<qint64>( peer->fallbackReceived ) );
    json.insert( QStringLiteral( "outOfOrder" ), static_cast<qint64>( peer->outOfOrder ) );
    json.insert( QStringLiteral( "replayed" ), static_cast<qint64>( peer->replayed ) );
    json.insert( QStringLiteral( "droppedLate" ), static_cast<qint64>( peer->droppedLate ) );
    json.insert( QStringLiteral( "authFailed" ), static_cast<qint64>( peer->authFailed ) );
    json.insert( QStringLiteral( "sealedFrames" ), static_cast<qint64>( peer->sendKey->sealedFrames() ) );
    json.insert( QStringLiteral( "receiveKeyAuthFailures" ), peer->receiveKey ? static_cast<qint64>( peer->receiveKey->authFailures() ) : 0 );
    json.insert( QStringLiteral( "receiveKeyRetired" ), peer->receiveKey && peer->receiveKey->retired() );
    json.insert( QStringLiteral( "lost" ), peer->receiveKey ? static_cast<qint64>( peer->receiveKey->lost() ) : 0 );
    json.insert( QStringLiteral( "probesSent" ), static_cast<qint64>( peer->probesSent ) );
    peers.append( json );
  }
  QJsonObject json;
  json.insert( QStringLiteral( "sessionId" ), m_sessionId.toString( QUuid::WithoutBraces ) );
  json.insert( QStringLiteral( "localPort" ), m_localPort );
  json.insert( QStringLiteral( "sendHandoffP50Usecs" ), percentileOf( m_sendHandoffUsecs, 50 ) );
  json.insert( QStringLiteral( "sendHandoffP99Usecs" ), percentileOf( m_sendHandoffUsecs, 99 ) );
  json.insert( QStringLiteral( "receiveHandoffP50Usecs" ), percentileOf( m_receiveHandoffUsecs, 50 ) );
  json.insert( QStringLiteral( "receiveHandoffP99Usecs" ), percentileOf( m_receiveHandoffUsecs, 99 ) );
  json.insert( QStringLiteral( "peers" ), peers );
  return json;
}

void UdpLiveChannelWorker::tellChannel( std::function<void( UdpLiveChannel& )> call )
{
  UdpLiveChannel* channel = mp_channel;
  if( channel == nullptr )
    return;
  if( channel->thread() == QThread::currentThread() )
  {
    call( *channel );
    return;
  }
  QMetaObject::invokeMethod( channel, ThreadHandOff::wrap( [ channel, call = std::move( call ) ]() { call( *channel ); } ), Qt::QueuedConnection );
}

LiveChannelPeer* UdpLiveChannelWorker::findPeer( const QUuid& participant ) const
{
  for( const std::unique_ptr<LiveChannelPeer>& peer : m_peers )
  {
    if( peer->participant == participant )
      return peer.get();
  }
  return nullptr;
}

SmartLiveChannelPath::Facts UdpLiveChannelWorker::factsOf( const LiveChannelPeer& peer ) const
{
  SmartLiveChannelPath::Facts facts;
  facts.hasMaterial = peer.receiveKey != nullptr;
  facts.directLink = peer.directLink;
  facts.openedAtMsecs = peer.openedAtMsecs;
  facts.heardAtMsecs = peer.heardAtMsecs;
  facts.peerHearsUsAtMsecs = peer.peerHearsUsAtMsecs;
  facts.hasLearnedAddress = peer.learnedAddress.has_value();
  facts.lastSprayAtMsecs = peer.lastSprayAtMsecs;
  facts.lastProbeAtMsecs = peer.lastProbeAtMsecs;
  return facts;
}

quint32 UdpLiveChannelWorker::mediaTimestamp() const
{
  return static_cast<quint32>( static_cast<quint64>( m_mediaMsecs() ) & 0xFFFFFFFFu );
}

void UdpLiveChannelWorker::onDatagram( const QByteArray& datagram, const NetworkAddress& from )
{
  receive( datagram, from, QUuid(), LiveChannelFrameReceiver::nowNsecs() );
}

void UdpLiveChannelWorker::receive( const QByteArray& frame, const std::optional<NetworkAddress>& udp_source, const QUuid& tcp_sender, qint64 received_at_nsecs )
{
  if( m_closed )
    return;

  LiveChannelFrame::Rejection rejection = LiveChannelFrame::Rejection::None;
  std::optional<LiveChannelFrame::Header> header = LiveChannelFrame::readHeader( frame, &rejection );
  LiveChannelPeer* peer = header.has_value() ? m_peerByReceiverId.value( header->receiverId, nullptr ) : nullptr;
  if( peer == nullptr || !peer->receiveKey || ( !tcp_sender.isNull() && peer->participant != tcp_sender ) )
  {
    // Another session's, a stranger's, a scanner's, a frame on a link that is not its pair's: silent, a hostile LAN could fill the log.
    if( mp_networkStats != nullptr )
      mp_networkStats->noteLiveChannelUnframed();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "dropping an unframed" << ( udp_source.has_value() ? "datagram" : "fallback frame" )
                          << "of" << frame.size() << "bytes, rejection" << static_cast<int>( rejection );
    return;
  }

  // The mask off first: the stream and the sequence are only known then. A frame that cannot be unmasked is a forgery, as one that fails the tag.
  const LiveChannelReceiveKey::Opened opened = peer->receiveKey->unmask( *header, frame ) ? peer->receiveKey->open( *header, frame, m_nowMsecs() )
                                                                                          : LiveChannelReceiveKey::Opened();
  const bool channel_stream = header->unmasked && header->streamId == LiveChannelFrame::c_channelStreamId;
  switch( opened.outcome )
  {
  case LiveChannelReceiveKey::Outcome::AuthFailed:
    ++peer->authFailed;
    if( mp_networkStats != nullptr )
      mp_networkStats->noteLiveChannelAuthFailed();
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "a frame for receiver id" << header->receiverId << "did not open -- dropped";
    if( peer->receiveKey->retired() && !peer->receiveKeyRetiredSaid )
    {
      peer->receiveKeyRetiredSaid = true;
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "the key" << peer->receiveKey->fingerprint().toHex() << "failed to open"
                             << peer->receiveKey->authFailures() << "frames: retired, nothing more is opened under it";
    }
    return;
  case LiveChannelReceiveKey::Outcome::Duplicate:
    if( !channel_stream ) // a probe sprayed to several of our addresses arrives more than once by design
    {
      ++peer->replayed;
      if( mp_networkStats != nullptr )
        mp_networkStats->noteLiveChannelReplayed();
    }
    return;
  case LiveChannelReceiveKey::Outcome::Late:
    if( !channel_stream )
    {
      ++peer->droppedLate;
      if( mp_networkStats != nullptr )
        mp_networkStats->noteLiveChannelDroppedLate();
    }
    return;
  case LiveChannelReceiveKey::Outcome::Delivered:
  case LiveChannelReceiveKey::Outcome::OutOfOrder:
    break;
  }

  // Opened and fresh: only now does the datagram say anything about where the peer is.
  if( udp_source.has_value() )
  {
    peer->heardAtMsecs = m_nowMsecs();
    if( !peer->learnedAddress.has_value() || !( *peer->learnedAddress == *udp_source ) )
    {
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "hears receiver id" << header->receiverId << "from" << qPrintable( udp_source->toString() );
      peer->learnedAddress = udp_source;
    }
  }
  if( channel_stream )
  {
    onChannelPayload( *peer, opened.payload );
  }
  else
  {
    if( udp_source.has_value() )
      ++peer->received;
    else
      ++peer->fallbackReceived;
    if( opened.outcome == LiveChannelReceiveKey::Outcome::OutOfOrder )
      ++peer->outOfOrder;
    if( mp_networkStats != nullptr )
    {
      if( udp_source.has_value() )
        mp_networkStats->noteLiveChannelReceived();
      else
        mp_networkStats->noteLiveChannelFallbackReceived();
      if( opened.outcome == LiveChannelReceiveKey::Outcome::OutOfOrder )
        mp_networkStats->noteLiveChannelOutOfOrder();
    }
  }

  const QUuid from = peer->participant;
  const quint32 generation = peer->generation;
  const bool path_changed = redecide( *peer );
  const LiveChannelPath path = peer->path;
  if( !channel_stream )
  {
    noteSample( m_receiveHandoffUsecs, static_cast<double>( LiveChannelFrameReceiver::nowNsecs() - received_at_nsecs ) / 1000.0 );
    if( !m_receiverSlot.deliver( from, header->streamId, opened.sequence, opened.timestampMsecs, opened.payload, received_at_nsecs ) )
    {
      tellChannel( [ from, stream_id = header->streamId, sequence = opened.sequence, timestamp = opened.timestampMsecs, payload = opened.payload ](
                     UdpLiveChannel& channel ) { channel.onWorkerFrameReceived( from, stream_id, sequence, timestamp, payload ); } );
    }
  }
  if( path_changed && !m_closed )
  {
    tellChannel( [ from, path, generation ]( UdpLiveChannel& channel ) { channel.onWorkerPathChanged( from, path, generation ); } );
  }
}

void UdpLiveChannelWorker::onChannelPayload( LiveChannelPeer& peer, const QByteArray& payload )
{
  if( payload.size() < c_channelPayloadBytes || static_cast<quint8>( payload.at( 0 ) ) < c_channelPayloadVersion )
    return;
  if( static_cast<quint8>( payload.at( 1 ) ) != c_channelKindProbe )
    return; // a kind of a newer build: nothing to do with it here
  if( ( static_cast<quint8>( payload.at( 2 ) ) & c_probeFlagHearing ) != 0 )
    peer.peerHearsUsAtMsecs = m_nowMsecs();
}

bool UdpLiveChannelWorker::sendToPeer( LiveChannelPeer& peer, quint8 stream_id, const QByteArray& bytes, QByteArray* fallback_frame )
{
  if( !peer.receiveKey )
    return false; // not a working pair (yet)
  const SmartLiveChannelPath::Facts facts = factsOf( peer );
  const LiveChannelPath path = SmartLiveChannelPath::path( facts, m_settings.timing, m_nowMsecs() );
  const bool by_udp = path == LiveChannelPath::Udp && peer.learnedAddress.has_value();
  const bool by_tcp = ( path == LiveChannelPath::Probing || path == LiveChannelPath::Tcp ) && facts.directLink;
  if( !by_udp && !by_tcp )
  {
    // No relayed channel (it needs a per-session cap, not built): the plugin sees None and uses PluginData.
    ++peer.notSent;
    if( mp_networkStats != nullptr )
      mp_networkStats->noteLiveChannelNotSent();
    return false;
  }

  const quint32 peer_id = by_udp ? peerIdFor( peer, *peer.learnedAddress ) : peer.receiveKey->peerReceiverId( 0 );
  const QByteArray frame = peer.sendKey->seal( peer_id, stream_id, mediaTimestamp(), bytes, peer.longPending.test( stream_id ),
                                               static_cast<quint32>( m_settings.longGapMsecs ) );
  if( frame.isEmpty() )
  {
    // Once per key: at its limit every frame would say it again, fifty times a second.
    if( !peer.sealRefusedSaid && ( peer.sendKey->exhausted() || peer.sendKey->lastSequence( stream_id ) == std::numeric_limits<quint32>::max() ) )
    {
      peer.sealRefusedSaid = true;
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "the key" << peer.sendKey->fingerprint().toHex() << "sealed its limit: nothing more is sent under it";
    }
    else if( !peer.sendKey->exhausted() )
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "cannot seal a frame of" << bytes.size() << "bytes on stream" << stream_id << ": too large";
    return false;
  }
  peer.longPending.reset( stream_id );
  if( by_udp )
  {
    m_transport->send( frame, *peer.learnedAddress );
    ++peer.sent;
    if( mp_networkStats != nullptr )
      mp_networkStats->noteLiveChannelSent();
    return true;
  }
  ++peer.fallbackSent;
  if( mp_networkStats != nullptr )
    mp_networkStats->noteLiveChannelFallbackSent();
  *fallback_frame = frame; // the caller emits fallbackFrameReady(), outside any loop over the peers
  return true;
}

void UdpLiveChannelWorker::sendProbe( LiveChannelPeer& peer, SmartLiveChannelPath::ProbeTarget target )
{
  const qint64 now = m_nowMsecs();
  QByteArray payload( c_channelPayloadBytes, '\0' );
  payload[ 0 ] = static_cast<char>( c_channelPayloadVersion );
  payload[ 1 ] = static_cast<char>( c_channelKindProbe );
  payload[ 2 ] = static_cast<char>( SmartLiveChannelPath::hearing( factsOf( peer ), m_settings.timing, now ) ? c_probeFlagHearing : 0 );
  // One seal per address, each under that path's id: two networks never see the same bytes, nor the same id.
  QList<NetworkAddress> targets;
  if( target == SmartLiveChannelPath::ProbeTarget::AllEndpoints )
  {
    targets = peer.endpoints;
    peer.lastSprayAtMsecs = now;
  }
  if( peer.learnedAddress.has_value() && !targets.contains( *peer.learnedAddress ) )
    targets.append( *peer.learnedAddress );
  for( const NetworkAddress& to : std::as_const( targets ) )
  {
    const QByteArray probe = peer.sendKey->seal( peerIdFor( peer, to ), LiveChannelFrame::c_channelStreamId, mediaTimestamp(), payload,
                                                 peer.longPending.test( LiveChannelFrame::c_channelStreamId ), static_cast<quint32>( m_settings.longGapMsecs ) );
    if( probe.isEmpty() )
      return;
    m_transport->send( probe, to );
  }
  peer.longPending.reset( LiveChannelFrame::c_channelStreamId );
  peer.lastProbeAtMsecs = now;
  ++peer.probesSent;
}

bool UdpLiveChannelWorker::redecide( LiveChannelPeer& peer )
{
  const LiveChannelPath path = SmartLiveChannelPath::path( factsOf( peer ), m_settings.timing, m_nowMsecs() );
  if( path == peer.path )
    return false;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "of session" << qPrintable( m_sessionId.toString( QUuid::WithoutBraces ) ) << "path to"
                        << qPrintable( peer.participant.toString( QUuid::WithoutBraces ) ) << ":" << qPrintable( liveChannelPathName( peer.path ) )
                        << "->" << qPrintable( liveChannelPathName( path ) );
  peer.path = path;
  peer.longPending.set(); // every stream's next frame carries its full counter: a receiver that lost count on the old path recovers at once
  return true;
}

quint32 UdpLiveChannelWorker::peerIdFor( LiveChannelPeer& peer, const NetworkAddress& destination )
{
  for( const auto& [ address, index ] : std::as_const( peer.idIndexByDestination ) )
  {
    if( address == destination )
      return peer.receiveKey->peerReceiverId( index );
  }
  const int index = std::min( peer.nextIdIndex, LiveChannelSecretKeys::c_receiverIdCount - 1 );
  if( peer.nextIdIndex >= LiveChannelSecretKeys::c_receiverIdCount && !peer.idsSpentSaid )
  {
    peer.idsSpentSaid = true;
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "used every receiver id of" << qPrintable( peer.participant.toString( QUuid::WithoutBraces ) )
                          << ": the last one stays for every new path";
  }
  peer.nextIdIndex = std::min( peer.nextIdIndex + 1, LiveChannelSecretKeys::c_receiverIdCount );
  // Bounded: the peer's listed endpoints and the address it is heard from; an older destination forgotten is given a new id if it comes back.
  if( peer.idIndexByDestination.size() > c_maxEndpoints )
    peer.idIndexByDestination.removeFirst();
  peer.idIndexByDestination.append( { destination, index } );
  return peer.receiveKey->peerReceiverId( index );
}

void UdpLiveChannelWorker::changeIds( LiveChannelPeer& peer, const char* why )
{
  if( peer.idIndexByDestination.isEmpty() )
    return;
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "changes the receiver ids towards" << qPrintable( peer.participant.toString( QUuid::WithoutBraces ) ) << ":" << why;
  peer.idIndexByDestination.clear(); // every destination takes the next unused id at its next frame
}

void UdpLiveChannelWorker::checkLocalEndpoints( qint64 now_msecs )
{
  if( m_localEndpointsReadAtMsecs >= 0 && now_msecs - m_localEndpointsReadAtMsecs < c_localEndpointsReadMsecs )
    return;
  m_localEndpointsReadAtMsecs = now_msecs;
  const QList<NetworkAddress> endpoints = m_transport->localEndpoints( c_maxEndpoints );
  if( endpoints == m_localEndpoints )
    return;
  m_localEndpoints = endpoints;
  for( const std::unique_ptr<LiveChannelPeer>& peer : m_peers )
    changeIds( *peer, "our addresses changed" );
}

void UdpLiveChannelWorker::noteSample( QList<double>& samples, double value )
{
  samples.append( value );
  if( samples.size() > c_maxHandoffSamples )
    samples.removeFirst();
}
