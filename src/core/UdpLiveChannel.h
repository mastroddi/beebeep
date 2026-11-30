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


#ifndef MM_UDPLIVECHANNEL_H
#define MM_UDPLIVECHANNEL_H

#include "LiveChannel.h"
#include "LiveChannelPairRecord.h"
#include "LiveChannelReceiverSlot.h"
#include "LiveChannelSendKey.h"
#include "LiveChannelTransportInterface.h"
#include "UdpLiveChannelWorker.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMutex>
#include <QObject>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class NetworkStats;
class PluginSessionControlPayload;
class QThread;

/**
 * @class UdpLiveChannel
 * @brief The host's side of a live session's LiveChannel: Core's half (the pairs, the keys' creation, the material) over a worker on the live channel's thread.
 *
 * Owned by the session's runtime in PluginHost, which opens it for a mode
 * whose manifest sets needsLiveChannel, carries its material in the Start
 * and the Ack( 0 ), routes a Message::Type::LiveChannelFrame in through
 * onFallbackFrame() and posts the fallbackFrameReady() frames on the direct
 * link. **A star around the inviter** for now: a pair per participant whose
 * material travelled.
 *
 * **Two threads, one owner per piece of state.** The socket, the receive
 * keys and their windows, the probes, the path decisions and the counters
 * are the UdpLiveChannelWorker's, on the thread given at construction
 * (PluginHost's one LiveChannelThread); this object stays on Core's thread
 * and keeps the pair records: the send keys it minted (shared with the
 * worker, read here only for the material), the receive keys' fingerprints, the
 * direct-link facts it pushed, and the paths the worker last published.
 * Every call into the worker is posted; **Core blocks on the worker only
 * to open, close, read the console's view and delete it, and the worker
 * never waits for Core** (nor reads anything of Core's: its clocks are
 * copies, the direct-link facts are pushed). The plugin's calls (send(), sendTo(), pathTo(),
 * setFrameReceiver()) are safe from any thread. Without a thread (a unit
 * test's inline mode) the worker lives on this object's thread and every
 * call is direct, exactly as before the split.
 *
 * **"Directly linked now" is pushed, not asked**: the worker cannot call
 * into Core, so refreshDirectLinks() asks the host's check on Core's
 * thread and posts a change -- at every entry on Core's thread and when the
 * host re-checks a path. The host re-checks once more when it carries a
 * fallback frame, and its answer is the last word.
 */
class UdpLiveChannel : public QObject, public LiveChannel
{
  Q_OBJECT
public:
  /** @brief The [Plugins] numbers the channel runs on. */
  using Settings = UdpLiveChannelWorker::Settings;

  /**
   * @param session_id The session the channel serves (the console and the log name it).
   * @param local_is_inviter This side put the session together: it seals FromInviter, opens ToInviter.
   * @param settings The [Plugins] numbers the channel runs on, copied.
   * @param transport The socket; owned from now on, moved to worker_thread with the worker.
   * @param network_stats The process counters (thread-safe); nullptr in a test that does not look at them.
   * @param worker_thread Where the worker runs; nullptr: on this object's thread, every call direct (the unit tests' inline mode).
   * @param parent The owner; null for a parentless channel.
   */
  UdpLiveChannel( const QUuid& session_id, bool local_is_inviter, const Settings& settings, std::unique_ptr<LiveChannelTransportInterface> transport,
                  NetworkStats* network_stats, QThread* worker_thread = nullptr, QObject* parent = nullptr );
  ~UdpLiveChannel() override;

  // Set-up, before open()
  void setMonotonicClock( std::function<qint64()> now_msecs );
  void setMediaClock( std::function<qint64()> media_msecs );
  void setKeySource( LiveChannelSendKey::KeySource key_source );
  /** @brief Whether a TCP link of our own reaches a participant now -- asked on Core's thread only, its answer pushed to the worker. No check: false. */
  void setDirectLinkCheck( std::function<bool( const QUuid& )> direct_link_check );

  /** @brief Binds the socket and starts the tick (blocking on the worker); false when no port could be bound (the session then has no channel). */
  bool open();
  [[nodiscard]] quint16 localPort() const noexcept { return m_localPort; }
  [[nodiscard]] inline const QUuid& sessionId() const noexcept { return m_sessionId; }

  // The pairs
  /** @brief Makes the pair with participant, minting our key for it; a pair that existed is replaced -- a new key. */
  void addPeer( const QUuid& participant );
  [[nodiscard]] bool hasPeer( const QUuid& participant ) const;
  /** @brief The peer's key has arrived: the pair works both ways. */
  [[nodiscard]] bool hasMaterialFrom( const QUuid& participant ) const;
  /** @brief Writes our material for participant -- our key for it, our endpoints, our newest format -- into control. Nothing when there is no such pair. */
  void writeMaterialInto( const QUuid& participant, PluginSessionControlPayload& control ) const;
  /**
   * @brief Takes the peer's material from control (its Start or its Ack( 0 )); false when it carries none, the key is malformed or there is no pair.
   *
   * The same key again (a re-posted Start, a repeated Ack) keeps the windows and the proof and only refreshes the endpoints; a different key
   * starts the pair over -- no proof, no learned address, Probing again -- since nothing heard under the old one says anything about the new one.
   * **Deliberately no grace for the old key**: the peer stops sealing under it the moment it mints the new one, so only frames already in
   * flight are lost, and a key the design calls dead is not kept alive.
   */
  bool takeMaterial( const QUuid& participant, const PluginSessionControlPayload& control );
  [[nodiscard]] QList<QUuid> peers() const;

  /** @brief A Message::Type::LiveChannelFrame from participant over the TCP link: handed to the worker, stamped with the time Core handed it over. */
  void onFallbackFrame( const QUuid& from, const QByteArray& frame );

  /** @brief Pushes every direct-link fact that changed to the worker: called at each entry on Core's thread and by the host when it re-checks a path. */
  void refreshDirectLinks();

  /** @brief Re-decides every path and sends the probes due: on the worker's timer, and by the host's tick (and a test's clock). */
  void evaluate();

  /** @brief Stops the tick, the socket and the receiver (blocking on the worker): nothing is sent, received or delivered after it. The owner deletes the object later. */
  void close();

  /** @brief The console's view (liveChannels), read on the worker: the session, the port, the handoff delays, per peer the path, the address, the counters, the fingerprints and receiver ids -- **never a key**. */
  [[nodiscard]] QJsonObject toJson() const;

  // LiveChannel
  [[nodiscard]] int maxPayloadBytes() const override;
  bool send( quint8 stream_id, const QByteArray& bytes ) override;
  bool sendTo( const QUuid& participant, quint8 stream_id, const QByteArray& bytes ) override;
  [[nodiscard]] LiveChannelPath pathTo( const QUuid& participant ) const override;
  bool setFrameReceiver( LiveChannelFrameReceiver* receiver ) override;

signals:
  /** @brief A frame from from on one of the plugin's streams, opened and fresh (new or out of order), by either path -- only when no receiver is set. */
  void frameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes );
  /** @brief The path to participant changed (SmartLiveChannelPath), already published to pathTo(). */
  void pathChanged( const QUuid& participant, LiveChannelPath path );
  /** @brief A sealed frame to carry on the direct TCP link to participant, as a Message::Type::LiveChannelFrame. */
  void fallbackFrameReady( const QUuid& participant, const QByteArray& frame );

private:
  [[nodiscard]] LiveChannelPairRecord* findPair( const QUuid& participant ) const;
  /** @brief A random receiver id no pair of this channel holds, never 0: what the peer's frames will name us by. */
  /** @brief A new send key whose 16 receiver ids are none of another pair's; null when the key source keeps clashing. */
  [[nodiscard]] std::shared_ptr<LiveChannelSendKey> mintSendKey() const;
  [[nodiscard]] bool onWorkerThread() const;
  /** @brief Runs call on the worker: directly when already there, else posted to it -- the call names the worker, never this object. */
  void post( std::function<void( UdpLiveChannelWorker& )> call ) const;
  /** @brief Runs call on the worker and waits for it: directly when already there, or when its thread has stopped. */
  void runAndWait( const std::function<void( UdpLiveChannelWorker& )>& call ) const;
  bool sendFrom( const QUuid& participant, quint8 stream_id, const QByteArray& bytes );
  // The worker's results, posted to this object by UdpLiveChannelWorker::tellChannel(): on this object's thread.
  friend class UdpLiveChannelWorker;
  void onWorkerPathChanged( const QUuid& participant, LiveChannelPath path, quint32 generation );
  void onWorkerFrameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes );
  void onWorkerFallbackFrame( const QUuid& participant, const QByteArray& frame );

  QUuid m_sessionId;
  bool m_localIsInviter;
  Settings m_settings;
  LiveChannelReceiverSlot m_receiverSlot;  /**< Before the worker: it outlives it. */
  UdpLiveChannelWorker* mp_worker;         /**< Owned; set once in the constructor, deleted on its own thread in the destructor. */
  LiveChannelSendKey::KeySource m_keySource;
  std::function<bool( const QUuid& )> m_directLinkCheck;
  quint16 m_localPort{ 0 };
  QList<NetworkAddress> m_localEndpoints;  /**< What the Start and the Ack( 0 ) name: read once at open(), not at every post. */
  std::atomic<bool> m_closed{ false };
  std::vector<std::unique_ptr<LiveChannelPairRecord>> m_pairs; /**< Core's thread only. */
  quint32 m_pairGenerations{ 0 };          /**< Every making of a pair gets the next: the worker's paths name it. */
  mutable QMutex m_publishedMutex;         /**< Guards m_publishedPaths: written on Core's thread, read by any. */
  QHash<QUuid, LiveChannelPath> m_publishedPaths;
};

#endif // MM_UDPLIVECHANNEL_H
