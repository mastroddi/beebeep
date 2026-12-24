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


#ifndef MM_PRESENCEANNOUNCER_H
#define MM_PRESENCEANNOUNCER_H

#include "AnnounceConfig.h"
#include "DiscoveryDatagramKey.h"
#include "DiscoveryDatagramRefusal.h"
#include "DiscoveryPeerMemory.h"
#include "HeardAnnounce.h"
#include "JoinedNetwork.h"
#include "LocalAnnounce.h"
#include "NetworkAddress.h"
#include "OwnAnnounceScope.h"
#include "SmartAnnounceIdSchedule.h"
#include "SmartAnnounceSchedule.h"
#include "SmartAnswerBudget.h"
#include "SmartUnreachedAnswer.h"

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QUuid>

#include <functional>

class AnnouncePayload;
class NetworkStats;

/**
 * @class PresenceAnnouncer
 * @brief The lease on the network thread: sends this node's anonymous Announce and Bye, and reads the ones it hears.
 *
 * **Anonymous**: an Announce names nobody. Each scope -- a joined
 * network's interface, keyed "if:<index>:<network id>", and the unicast
 * runs -- announces under an id of its own (SmartAnnounceIdSchedule): the
 * public half of a key made for it, which signs it. An id is new at every
 * start, every change of the joined networks and every
 * AnnounceConfig::idPeriodSecs, so a listener can tie no two networks and
 * no two periods to one device. Who is behind an id is told only on a link
 * (Core's AnnounceBinding), and comes back here as setBindings(), so a
 * dial still knows whom it aims at.
 *
 * Frames every datagram under the network password's key (NetworkManager
 * derives it before start()); sends when SmartAnnounceSchedule says so.
 * What it sends leaves as datagramReady() (one datagram per interface, for
 * every active discovery transport) or unicastReady() (a newcomer's
 * answer); what the transports hear comes in through onDatagramReceived().
 *
 * **The receiver's half before Core**: unframe, decode, our own ids
 * dropped, the counter against DiscoveryPeerMemory (a repeat or a replay
 * costs a comparison, never a verify), the signature under the id itself
 * -- the only check there is: nobody can speak under an id whose key it
 * does not hold -- then announceAccepted(), the dial, and the newcomer's
 * answer. Nothing about a datagram is logged above debug or reaches a
 * connection; every drop is counted.
 *
 * **Sight before the dial**: under a network password, sealed by it, an
 * Announce carries one CircleToken per circle (none in clear: there the
 * link judges), and one out of sight of ours
 * (CircleSight on the tokens) is neither dialed nor answered: the two
 * installations do not exist for each other. An id that comes into sight,
 * by its change or ours, is dialed at its next Announce
 * (DiscoveryPeerMemory::noteSight()).
 *
 * **The verifies a tick allows are capped** for an id not heard yet
 * (AnnounceConfig::maxNewPeerVerifiesPerTick): a flood of fresh ids cannot
 * own the network thread. **A known id is always verified**: any mark on
 * it would let a replayer shadow its real renewals.
 *
 * **Signals, not an interface, are the test seam**: a QSignalSpy on
 * datagramReady()/unicastReady()/peerAnnounced() sees everything it does.
 */
class PresenceAnnouncer : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Constructs an announcer that sends nothing until start().
   * @param local_uuid This node's uuid: never in an Announce, only in the proofs Core sends that our ids are ours (ownScopes()).
   * @param clock Monotonic milliseconds; the schedules', the memory's and the answers' clock.
   * @param random A uniform random value below its argument; the schedules' jitter.
   * @param id_factory Makes each new id (AnnounceId::fresh(); a test's fixed keys).
   * @param parent Optional QObject parent.
   */
  PresenceAnnouncer( const QUuid& local_uuid, SmartAnnounceSchedule::MonotonicClock clock, SmartAnnounceSchedule::RandomBelow random,
                     SmartAnnounceIdSchedule::IdFactory id_factory = &AnnounceId::fresh, QObject* parent = Q_NULLPTR );
  ~PresenceAnnouncer() override;

  /** @brief Where the counters go; not owned, may be nullptr. */
  void setNetworkStats( NetworkStats* p_network_stats ) noexcept;

  /**
   * @brief Starts the burst, under fresh ids.
   * @param listen_port The TCP port the Announce tells peers to dial.
   * @param key The datagram key of this start (NetworkManager derives it); invalid: datagrams in clear (Open form).
   * @param listen_only_key The saved network password's key while it does not apply: a datagram it opens is only
   *        told (ownPasswordHeard()), never read; invalid: none.
   */
  void start( quint16 listen_port, const DiscoveryDatagramKey& key, const DiscoveryDatagramKey& listen_only_key = DiscoveryDatagramKey() );

  /**
   * @brief Sends the Bye pair -- the second one after AnnounceConfig::byeRepeatMsecs, **blocking** this thread -- then forgets everything.
   *
   * Blocking on purpose: it runs from NetworkManager::stop(), itself called
   * blocking-queued while the process quits or the network is rebuilt;
   * the sockets close right after, so a timer would never fire.
   */
  void stop();

  /** @brief Whether start() ran and stop() has not. */
  [[nodiscard]] inline bool isStarted() const noexcept;

  /** @brief Whether Announces are scheduled: started, not departed. */
  [[nodiscard]] bool isAnnouncing() const noexcept;

  /**
   * @brief The unicast scope's Announce for the addresses a round asks one by one: always "new here"; empty while nothing is announced.
   *
   * **Never lastAnnounceDatagram()**: a round lasts minutes, and the last
   * Announce stops being "new here" at the next one, seconds later. Who
   * hears that one dials us but never answers, and where no dial reaches
   * us (a NAT, our own firewall) the answer is the only way to meet.
   * **Signed again after each Announce of ours**, at the first address
   * that needs it, and whenever the id or the circles change: its
   * counter, validity and tokens are never older than one renewal. A
   * receiver reads no clock in it, only a counter that grows.
   */
  [[nodiscard]] QByteArray roundAnnounceDatagram();

  /** @brief The last Announce of the unicast scope, as framed; empty before the first. */
  [[nodiscard]] inline const QByteArray& lastAnnounceDatagram() const noexcept;

  /** @brief The last Announce of each interface's scope, as framed: re-sent unchanged to a transport that starts later (a multicast search). */
  [[nodiscard]] inline const QHash<int, QByteArray>& lastAnnounceDatagrams() const noexcept;

  /**
   * @brief The networks this machine is on: one scope per interface, keyed by its network's id.
   *
   * **A scope that changes renews every id**: the café's Wi-Fi after the
   * office's, on the same interface, never shares an id with it.
   */
  void setJoinedNetworks( const QList<JoinedNetwork>& joined_networks );

  /** @brief Who is behind each id our linked peers told us (Core's binding table): a dial of a bound id is aimed at its uuid. */
  void setBindings( const QHash<QByteArray, QUuid>& bindings );

  /** @brief Our ids now, one entry per scope, for Core to tell on links (ownIdsChanged() says when they change). */
  [[nodiscard]] QList<OwnAnnounceScope> ownScopes() const;

  /** @brief Our dial toward network_address ended on the wire with no handshake: the ids heard there are answered by unicast from now on (SmartUnreachedAnswer). */
  void noteDialFailed( const NetworkAddress& network_address );

  /** @brief A link to uuid came up: its bound ids are no longer answered as unreached. */
  void noteLinked( const QUuid& uuid );

  /** @brief Whether an Announce from host, sent from source_port and heard on arrival_port, may be answered by unicast to its source. */
  using AnswerAdmission = std::function<bool( const QHostAddress& host, quint16 source_port, quint16 arrival_port )>;

  /**
   * @brief The door every unicast answer passes (NetworkManager::answersAnnounceFrom()); empty, every source.
   *
   * **Deliberately the network's knowledge, not the announcer's**: which
   * networks are ours and which hosts are listed live with the network.
   */
  void setAnswerAdmission( AnswerAdmission admission );

public slots:
  /** @brief Replaces the numbers; the schedules read them from their next decision. */
  void setConfig( const AnnounceConfig& config );

  /**
   * @brief The TCP port the Announce tells from now on, when the listener came back on another one.
   *
   * **Deliberately announces nothing**: the sockets are being opened again
   * around it, and an Announce lost on a dead one would still start the
   * cooldown, making the search that follows wait it out. Whoever opens
   * them announces right after: restart() at a resume, requestAnnounce() by the search.
   */
  void setListenPort( quint16 listen_port );

  /** @brief Replaces our circles and node class; a change is announced at once (through the cooldown). */
  void setLocalAnnounce( const LocalAnnounce& local_announce );

  /** @brief The start burst again, under fresh ids: a wake-up, the network back, our addresses changed. */
  void restart();

  /**
   * @brief One Announce flagged "new here" as soon as the cooldown allows ("search users"): every peer not connected to us dials us.
   * @return True if it left at once; false if deferred, or if nothing can be sent.
   */
  bool requestAnnounce();

  /** @brief The Bye pair without blocking (the OS is about to suspend); quiet both ways -- nothing sent, nothing heard -- until restart(). */
  void depart();

  /** @brief The per-tick bookkeeping: the verify budget refilled, the memory pruned, anything due sent. */
  void onTickEvent();

  /**
   * @brief One datagram a discovery transport read that starts with the magic.
   * @param interface_index The local interface it arrived on (QNetworkDatagram::interfaceIndex(); 0 if unknown).
   * @param arrival_port The port of our socket it arrived on: a real Announce on our own network comes from it.
   * @param destination_address The address it was sent to (QNetworkDatagram::destinationAddress(); null if unknown).
   */
  void onDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                           int interface_index, const QHostAddress& destination_address = QHostAddress() );

signals:
  /**
   * @brief One datagram per local interface, for every active discovery transport.
   * @param per_interface Interface index -> the datagram for it (its scope's id, circle tokens only under a network password); an interface not in it hears nothing.
   */
  void datagramReady( const QHash<int, QByteArray>& per_interface );

  /** @brief A datagram for one address only: the answer to a newcomer. */
  void unicastReady( const QByteArray& datagram, const QHostAddress& address, quint16 port );

  /** @brief An Announce flagged "new here" left (a start burst's first, a search), deferred or not -- the legacy bridge sends its old datagram with it. */
  void newHereAnnounced();

  /** @brief Our ids changed (a start, a rotation, the joined networks): Core tells them on its links again. */
  void ownIdsChanged( const QList<OwnAnnounceScope>& scopes );

  /**
   * @brief An Announce passed every check, is in sight and is worth a dial (SmartAnnounceSchedule::dialsAnnouncer(), or an id just come into sight): the peer is at this address and TCP port.
   * @param destination_address The address the Announce was sent to (one of ours, a broadcast, a multicast group); null if unknown.
   * @param peer_uuid Whose the id is, when a link told us (setBindings()); null for an id nobody bound: the dial is then to whoever answers there.
   */
  void peerAnnounced( const NetworkAddress& network_address, const QHostAddress& destination_address, const QUuid& peer_uuid );

  /**
   * @brief An Announce passed every check this class makes before Core -- for Core's lease table, every one, renewals included.
   *
   * interfaceClass is left at Other: NetworkManager, which knows the
   * interfaces, fills it in before it goes on (NetworkManager::announceHeard()).
   */
  void announceAccepted( const HeardAnnounce& heard );

  /** @brief A Bye verified under its own id: only Core, which knows the bindings, can read it as somebody's departure. */
  void byeAccepted( const QByteArray& id, quint64 counter );

  /**
   * @brief A discovery datagram of a BeeBEEP under another network password: our shape, a seal that did not open or the form our key does not take.
   *
   * On any network, every one counted alike.
   * @param sender_address Where it came from (unsigned: a hint, never a claim).
   */
  void otherPasswordHeard( const QHostAddress& sender_address );

  /**
   * @brief A discovery datagram sealed with our saved network password, which does not apply now: the listen-only key opened it.
   *
   * **Only told, never read**: what it carries is dropped, no peer is
   * learned, announced to or dialed from it.
   * @param sender_address Where it came from (unsigned: a hint, never a claim).
   */
  void ownPasswordHeard( const QHostAddress& sender_address );

private:
  /**
   * @struct PendingAnswer
   * @brief A newcomer's answer waiting for its random delay.
   */
  struct PendingAnswer
  {
    QByteArray id;
    QHostAddress address;
    quint16 port{ 0 };
    qint64 dueAtMsecs{ 0 };
    int interfaceIndex{ 0 }; /**< Heard there: the answer is that interface's Announce, the unicast scope's when it has none. */
  };

  /** @brief Whether a datagram unpackDatagram() refused opens under the listen-only key: our saved password, not applied now. */
  [[nodiscard]] bool isOfOwnPasswordNotApplied( const QByteArray& datagram ) const;
  /** @brief Whether a datagram unpackDatagram() refused is a BeeBEEP's under another network password: a seal that did not open, or the other form with a payload that decodes. */
  [[nodiscard]] bool isOfOtherPassword( const QByteArray& datagram, DiscoveryDatagramRefusal refusal ) const;

  /** @brief Whether circles judge here: sealed under a network password, the only place our tokens go and theirs are read. */
  [[nodiscard]] bool circlesCount() const noexcept;

  void service();
  void sendAnnounce( const SmartAnnounceSchedule::Due& due );

  /** @brief Whether our Announces carry our circles' tokens now. */
  [[nodiscard]] bool announcesTokens() const;
  /** @brief What every Announce of ours says, whichever scope it goes under: framedAnnounce() adds the rest. */
  [[nodiscard]] AnnouncePayload announceOfOurs( bool new_here, quint32 validity_secs ) const;
  /** @brief One Announce of scope's current id, framed; empty when it cannot be signed or framed. Takes the id's next counter. */
  [[nodiscard]] QByteArray framedAnnounce( const QString& scope, AnnouncePayload& announce, bool with_tokens );

  /** @brief One Bye per interface, each under its scope's current id. */
  [[nodiscard]] QHash<int, QByteArray> buildByes();

  /** @brief The datagram a pending answer sends: its interface's last Announce, or the unicast scope's. */
  [[nodiscard]] QByteArray answerDatagram( const PendingAnswer& answer ) const;

  /** @brief Remembers every current and next id as ours (a loop-back is dropped by it) and tells Core. */
  void noteOwnIds();

  void onAnnounceReceived( const QByteArray& payload, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                           int interface_index, const QHostAddress& destination_address );
  void onByeReceived( const QByteArray& payload );

  /**
   * @brief Whether the id heard from address:port on arrival_port gets a unicast answer now:
   *        the admission's door, one waiting answer per endpoint, answersPendingMax, the source's budget (which it then takes).
   */
  [[nodiscard]] bool admitsAnswer( const QByteArray& id, const QHostAddress& address, quint16 port, quint16 arrival_port, qint64 now_msecs );
  [[nodiscard]] bool spendVerify() noexcept;
  void cancelAnswer( const QByteArray& id );

  const QUuid m_localUuid;
  SmartAnnounceSchedule::MonotonicClock m_clock;
  LocalAnnounce m_localAnnounce;
  AnnounceConfig m_config;
  AnswerAdmission m_answerAdmission;   ///< See setAnswerAdmission().
  SmartAnswerBudget m_answerBudget;    ///< Answers per source address a window (answersPerSource).
  NetworkStats* mp_networkStats{ Q_NULLPTR };
  QHash<int, QString> m_scopeOfInterface;  /**< setJoinedNetworks(): each interface's scope key. */
  QHash<QByteArray, QUuid> m_bindings;     /**< setBindings(): bounded by Core (its linked peers' ids). */

  // One start of the network thread
  bool m_isStarted{ false };
  bool m_isDeparted{ false };     /**< Between depart() and restart(): what arrives is not read either. */
  quint16 m_listenPort{ 0 };
  DiscoveryDatagramKey m_key;
  DiscoveryDatagramKey m_listenOnlyKey; /**< The saved password's while it does not apply: start()'s listen_only_key. */
  SmartAnnounceSchedule m_schedule;
  SmartAnnounceIdSchedule m_ids;
  QHash<QByteArray, qint64> m_ownIds;   /**< Every id of ours still worth dropping when heard back -> when it stopped being current or next (0 while it is); pruned after validityMaxSecs. */
  QHash<int, QByteArray> m_lastAnnounces;
  QByteArray m_lastUnicastAnnounce;
  quint32 m_lastValiditySecs{ 0 };  /**< What the last Announce declared: a round's says the same. */
  QByteArray m_roundAnnounce;       /**< See roundAnnounceDatagram(); empty when it must be signed again. */
  QByteArray m_roundAnnounceId;     /**< The id m_roundAnnounce went under. */
  QHash<int, QByteArray> m_departureDatagrams; /**< The Byes of a depart(), re-sent once by m_byeRepeatTimer while still departed. */
  QTimer m_byeRepeatTimer;
  QTimer m_dueTimer;              /**< Serves the schedules and the answers between ticks: a burst at ~1 s and an answer inside [0, N/100 s) need finer than a tick. */

  // The receiver
  DiscoveryPeerMemory m_memory;
  int m_heardPeers{ 0 };                 /**< N_local, counted once per tick: the memory can be large under a flood, and N moves slowly. */
  QList<PendingAnswer> m_pendingAnswers; /**< At most one per id, and only for an id just verified: bounded like m_memory. */
  SmartUnreachedAnswer m_unreachedAnswer; /**< Which id heard but never reached gets our Announce back, and when. */
  int m_verifiesLeftThisTick{ 0 };
};

// Inline Functions
inline bool PresenceAnnouncer::isStarted() const noexcept { return m_isStarted; }
inline const QByteArray& PresenceAnnouncer::lastAnnounceDatagram() const noexcept
{
  return m_lastUnicastAnnounce;
}
inline const QHash<int, QByteArray>& PresenceAnnouncer::lastAnnounceDatagrams() const noexcept { return m_lastAnnounces; }

#endif // MM_PRESENCEANNOUNCER_H
