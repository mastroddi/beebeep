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

#ifndef MM_UDPLIVECHANNELWORKER_H
#define MM_UDPLIVECHANNELWORKER_H

#include "LiveChannelFrame.h"
#include "LiveChannelPeer.h"
#include "LiveChannelReceiveKey.h"
#include "LiveChannelSendKey.h"
#include "LiveChannelTransportInterface.h"
#include "SmartLiveChannelPath.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

class LiveChannelReceiverSlot;
class NetworkStats;
class QTimer;
class UdpLiveChannel;

/**
 * @class UdpLiveChannelWorker
 * @brief One live channel's socket, keys, windows, probes and path decisions, on the live channel's own thread.
 *
 * Owned by UdpLiveChannel, which posts every call to it and deletes it on
 * its thread. **One owner per piece of state**: everything here is touched
 * only on this object's thread; Core keeps the pair records
 * (LiveChannelPairRecord) and only reads the shared send keys' bytes.
 * Every frame is sealed once per recipient, under that pair's key, so a
 * channel of N pairs costs N seals per frame sent and nothing more.
 *
 * Receiving, cheapest check first (nothing about a datagram ever touches a
 * connection or a session record): the header (LiveChannelFrame::readHeader,
 * counted liveChannelUnframed), the receiver id known (else unframed too), the
 * mask off and the GCM open (liveChannelAuthFailed), the replay window (liveChannelReplayed,
 * liveChannelDroppedLate), then delivery -- to the plugin's receiver through
 * the LiveChannelReceiverSlot, or posted to the channel for Core's thread.
 * Only a datagram that opened and passed the window updates heard-at and
 * the learned address.
 *
 * **One receiver id per path** (RFC 9000 9.5), so an observer on two
 * networks cannot tell it is one call: our frames to the direct TCP link
 * carry the peer's id 0, and each UDP destination its own of ids 1-15, in
 * first-use order -- a probe sprayed to several addresses is sealed once
 * per address. **The ids change on a move**, on either side: the peer
 * heard from a new address is a new destination, so a new id; and this
 * side's own addresses changing gives every destination a new one, read
 * in evaluate() at most once a second (**deliberately not every probe
 * tick**: listing a phone's interfaces is not free). **Deliberately not
 * "the peer used a higher id of ours"**: each side would answer the
 * other's change with one of its own, for ever, spending every id; a peer
 * that really moved is heard from its new address. Past id 15 the last
 * one stays, said once.
 */
class UdpLiveChannelWorker : public QObject
{
  Q_OBJECT
public:
  /** @brief The [Plugins] numbers the channel runs on (UdpLiveChannel::Settings). */
  struct Settings
  {
    quint16 port{ 6475 };    /**< liveChannelPort; an ephemeral port when it cannot be bound. */
    int replayWindow{ 128 }; /**< liveChannelReplayWindow. */
    int longGapMsecs{ 2000 }; /**< liveChannelLongGapMsecs. */
    SmartLiveChannelPath::Timing timing;
  };

  /** @brief What open() bound. */
  struct Opened
  {
    quint16 port{ 0 };                /**< 0: nothing could be bound. */
    QList<NetworkAddress> endpoints;  /**< What the Start and the Ack( 0 ) name, read once here. */
  };

  /** @brief How many handoff delays the figures keep, the oldest dropped. */
  static constexpr int c_maxHandoffSamples = 1000;

  UdpLiveChannelWorker( const QUuid& session_id, bool local_is_inviter, const Settings& settings, std::unique_ptr<LiveChannelTransportInterface> transport,
                        NetworkStats* network_stats, LiveChannelReceiverSlot& receiver_slot );
  ~UdpLiveChannelWorker() override;

  // Set-up, before open()
  void setMonotonicClock( std::function<qint64()> now_msecs );
  void setMediaClock( std::function<qint64()> media_msecs );

  /** @brief Binds the socket and starts the tick. */
  Opened open();

  // The pairs, as Core decided them
  /** @brief Makes the pair with participant under send_key, the generation-th making of it; a pair that existed is replaced -- a new key. */
  void addPeer( const QUuid& participant, std::shared_ptr<LiveChannelSendKey> send_key, quint32 generation );
  /** @brief The peer's key arrived, different from any before: the pair starts over with it (no proof, no learned address). */
  void installReceiveKey( const QUuid& participant, std::shared_ptr<LiveChannelReceiveKey> receive_key, const QList<NetworkAddress>& endpoints, quint8 seal_format );
  /** @brief The same material again: the windows and the proof stay, the endpoints may be new (a peer that moved). */
  void refreshEndpoints( const QUuid& participant, const QList<NetworkAddress>& endpoints );
  /** @brief Whether a TCP link of our own reaches participant now, as Core sees it. */
  void setDirectLink( const QUuid& participant, bool direct_link );

  /** @brief A Message::Type::LiveChannelFrame from participant over the TCP link: the same checks as a datagram, the receiver id bound to that participant. */
  void onFallbackFrame( const QUuid& from, const QByteArray& frame, qint64 received_at_nsecs );

  /** @brief Re-decides every path and sends the probes due. */
  void evaluate();

  /** @brief Seals frame bytes on stream_id for every pair (participant null) or one, each on its path; queued_at_nsecs is when send() was called. */
  bool send( const QUuid& participant, quint8 stream_id, const QByteArray& bytes, qint64 queued_at_nsecs );

  /** @brief Stops the tick and the socket; nothing is sent or received after it. */
  void close();

  /** @brief The console's view of the channel -- never a key. */
  [[nodiscard]] QJsonObject toJson() const;

  /**
   * @brief The channel this worker tells, on the channel's thread: a frame for Core (no receiver set), a path changed for a making of
   * the pair, a sealed frame to carry on the TCP link. Set once, before the worker runs.
   */
  void setChannel( UdpLiveChannel* channel ) { mp_channel = channel; }

private:
  /**
   * @brief Runs call on the channel's thread: posted when this worker has a thread of its own, at once in the inline mode.
   *
   * **Deliberately a posted call, not a signal**: the one mechanism of
   * every hand-off between the two threads, both ways, each named to
   * ThreadSanitizer on its own token. A call posted to the channel is
   * dropped with it if the channel goes first.
   */
  void tellChannel( std::function<void( UdpLiveChannel& )> call );
  [[nodiscard]] LiveChannelPeer* findPeer( const QUuid& participant ) const;
  [[nodiscard]] SmartLiveChannelPath::Facts factsOf( const LiveChannelPeer& peer ) const;
  [[nodiscard]] quint32 mediaTimestamp() const;
  void onDatagram( const QByteArray& datagram, const NetworkAddress& from );
  void receive( const QByteArray& frame, const std::optional<NetworkAddress>& udp_source, const QUuid& tcp_sender, qint64 received_at_nsecs );
  void onChannelPayload( LiveChannelPeer& peer, const QByteArray& payload );
  bool sendToPeer( LiveChannelPeer& peer, quint8 stream_id, const QByteArray& bytes, QByteArray* fallback_frame );
  void sendProbe( LiveChannelPeer& peer, SmartLiveChannelPath::ProbeTarget target );
  bool redecide( LiveChannelPeer& peer );
  [[nodiscard]] quint32 peerIdFor( LiveChannelPeer& peer, const NetworkAddress& destination );
  void changeIds( LiveChannelPeer& peer, const char* why );
  void checkLocalEndpoints( qint64 now_msecs );
  static void noteSample( QList<double>& samples, double value );

  QUuid m_sessionId;
  bool m_localIsInviter;
  Settings m_settings;
  std::unique_ptr<LiveChannelTransportInterface> m_transport;
  NetworkStats* mp_networkStats;
  LiveChannelReceiverSlot& m_receiverSlot;
  UdpLiveChannel* mp_channel = nullptr; ///< Told on its own thread (tellChannel()); it owns this worker
  QTimer* mp_timer;                     /**< Child: evaluate() every probeIntervalMsecs while open. */
  std::function<qint64()> m_nowMsecs;
  std::function<qint64()> m_mediaMsecs;
  quint16 m_localPort{ 0 };
  bool m_closed{ false };
  std::vector<std::unique_ptr<LiveChannelPeer>> m_peers; /**< One per pair, bounded by the session's participants. */
  QHash<quint32, LiveChannelPeer*> m_peerByReceiverId;   /**< Our receiver ids, 16 per pair: how a datagram finds its key and peer. */
  QList<NetworkAddress> m_localEndpoints;                 /**< This side's addresses as last read: a change is a move, and every pair's ids change. */
  qint64 m_localEndpointsReadAtMsecs{ -1 };
  QList<double> m_sendHandoffUsecs;                      /**< send() called to the datagram written (or the fallback frame handed back). */
  QList<double> m_receiveHandoffUsecs;                   /**< Datagram read (or fallback frame handed over) to the frame given to the plugin. */
};

#endif // MM_UDPLIVECHANNELWORKER_H
