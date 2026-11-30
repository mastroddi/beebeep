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
#include "AnnounceCounter.h"
#include "CircleNetworkRule.h"
#include "DiscoveryDatagramKey.h"
#include "DiscoveryDatagramRefusal.h"
#include "DiscoveryPeerMemory.h"
#include "HeardAnnounce.h"
#include "LocalAnnounce.h"
#include "NetworkAddress.h"
#include "SmartAnnounceSchedule.h"
#include "SmartUnreachedAnswer.h"

#include <QByteArray>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QUuid>

#include <memory>
#include <optional>

class AnnouncePayload;
class NetworkStats;
class SigningIdentity;

/**
 * @class PresenceAnnouncer
 * @brief The lease on the network thread: sends this node's Announce and Bye, and reads the ones it hears.
 *
 * Builds, signs (its own SigningIdentity, derived from the E2E identity by
 * ServiceHost and moved in -- Core keeps its own) and frames every datagram
 * under the network password's key (NetworkManager derives it before start()); sends when
 * SmartAnnounceSchedule says so. What it sends leaves as datagramReady()
 * (every active discovery transport) or unicastReady() (a newcomer's
 * answer); what the transports hear comes in through onDatagramReceived().
 *
 * **The receiver's half before Core**: unframe, decode, our own uuid
 * dropped, the counter against DiscoveryPeerMemory (a repeat or a replay
 * costs a comparison, never a verify), the signature under the key the
 * Announce carries -- the only verify it gets: Core's pin check is a byte
 * compare of that key -- then peerAnnounced(), the dial of today, and the
 * newcomer's answer. Nothing about a datagram is logged above debug or
 * reaches a connection; every drop is counted.
 *
 * **Sight before the dial**: an Announce out of sight of ours
 * (CircleSight, our circles and class from the LocalAnnounce) still goes
 * on to Core -- the circles heard on the network are every Announce's --
 * but is neither dialed nor answered: the two installations do not exist
 * for each other. A pair that comes into sight, by its change or ours, is
 * dialed at its next Announce (DiscoveryPeerMemory::noteSight()).
 *
 * **The verifies a tick allows are capped** for a pair (uuid, signing key)
 * not heard yet (AnnounceConfig::maxNewPeerVerifiesPerTick; a Bye's verifies
 * count too): a flood of fresh uuids cannot own the network thread. **A known
 * pair is always verified**, whatever failed before it: its uuid and key are
 * public, and any mark on it would let a forger shadow its real renewals.
 * A forger of a known pair costs one verify per datagram it sends.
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
   * @param local_uuid This node's uuid: what it announces, and what it ignores when it hears it back.
   * @param clock Monotonic milliseconds; the schedule's, the memory's and the answers' clock.
   * @param random A uniform random value below its argument; the schedule's jitter.
   * @param parent Optional QObject parent.
   */
  PresenceAnnouncer( const QUuid& local_uuid, SmartAnnounceSchedule::MonotonicClock clock, SmartAnnounceSchedule::RandomBelow random,
                     QObject* parent = Q_NULLPTR );
  ~PresenceAnnouncer() override;

  /**
   * @brief Hands over the key the datagrams are signed with, and the E2E public key they carry.
   *
   * Without one, nothing is ever sent -- the receiver still works, so a node
   * with no identity (never the case once ServiceHost starts a network)
   * still finds its peers.
   */
  void setSigningIdentity( std::unique_ptr<SigningIdentity> signing_identity, const QByteArray& e2e_public_key );

  /** @brief The counter of this start of the network thread (Core::takeAnnounceCounter(): the one settings write). */
  void setCounter( const AnnounceCounter& counter );

  /** @brief Where the counters go; not owned, may be nullptr. */
  void setNetworkStats( NetworkStats* p_network_stats ) noexcept;

  /**
   * @brief Starts the burst.
   * @param listen_port The TCP port the Announce tells peers to dial.
   * @param key The datagram key of this start (NetworkManager derives it); invalid: datagrams in clear (Open form).
   */
  void start( quint16 listen_port, const DiscoveryDatagramKey& key );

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

  /** @brief Whether Announces are scheduled: started, able to sign, not departed. */
  [[nodiscard]] bool isAnnouncing() const noexcept;

  /**
   * @brief The last Announce sent, as framed; empty before the first. Re-sent unchanged to a transport that starts later (a multicast search).
   * @param with_circles The variant for a target where circles count (CircleNetworkRule); the one without them when we have none.
   */
  [[nodiscard]] inline const QByteArray& lastAnnounceDatagram( bool with_circles = false ) const noexcept;

  /** @brief Where circles count: an Announce heard on an interface where they do not is in sight whatever either side's circles, and its answer carries none. */
  void setCircleNetworkRule( const CircleNetworkRule& rule );

  /** @brief Our dial toward network_address ended on the wire with no handshake: the pairs heard there are answered by unicast from now on (SmartUnreachedAnswer). */
  void noteDialFailed( const NetworkAddress& network_address );

  /** @brief A link to uuid came up: it is no longer answered as unreached. */
  void noteLinked( const QUuid& uuid );

public slots:
  /** @brief Replaces the numbers; the schedule reads them from its next decision. */
  void setConfig( const AnnounceConfig& config );

  /** @brief Replaces what the Announce says of the profile; a change is announced at once (through the cooldown). */
  void setLocalAnnounce( const LocalAnnounce& local_announce );

  /**
   * @brief Whether Core shows that this identity is in use elsewhere (Core::identityInUseShown()).
   *
   * Only then is an Announce of our uuid under another key checked
   * (ownIdentityAnnounced()), from a budget of its own: one per tick,
   * **never the new peers' budget**, so a flood of our uuid under keys of
   * their own never delays a newcomer's verification, and with no warning
   * shown no signature is checked at all.
   */
  void setIdentityInUseShown( bool shown ) noexcept;

  /** @brief The start burst again: a wake-up, the network back, our addresses changed. */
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
   * @param destination_address The address it was sent to (QNetworkDatagram::destinationAddress(); null if unknown).
   */
  void onDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index,
                           const QHostAddress& destination_address = QHostAddress() );

signals:
  /**
   * @brief A datagram for every active discovery transport, in two variants when we have circles.
   * @param datagram Without our circles: for every target where circles do not count.
   * @param with_circles With them, for the targets where they count (CircleNetworkRule); empty when we have none, and datagram goes everywhere.
   */
  void datagramReady( const QByteArray& datagram, const QByteArray& with_circles );

  /** @brief A datagram for one address only: the answer to a newcomer. */
  void unicastReady( const QByteArray& datagram, const QHostAddress& address, quint16 port );

  /** @brief An Announce flagged "new here" left (a start burst's first, a search), deferred or not -- the legacy bridge sends its old datagram with it. */
  void newHereAnnounced();

  /**
   * @brief An Announce passed every check, is in sight and is worth a dial (SmartAnnounceSchedule::dialsAnnouncer(), or a pair just come into sight): the peer is at this address and TCP port.
   * @param destination_address The address the Announce was sent to (one of ours, a broadcast, a multicast group); null if unknown.
   * @param peer_uuid The announcer's uuid: the dial is to that peer, not to whoever else is linked from that address.
   */
  void peerAnnounced( const NetworkAddress& network_address, const QHostAddress& destination_address, const QUuid& peer_uuid );

  /**
   * @brief A copy of this installation announced itself: our uuid under our own signing key, signed, with a counter above the last one we sent.
   *
   * **A copy for certain, before any dial**: only a holder of our signing
   * key can sign it, and nobody can sign a counter above every one we sent
   * but a copy that sends its own. Checked cheapest first: our signing key
   * by its bytes (our uuid under another key is never told: anyone can sign
   * with a key of their own, so the signature would prove nothing and the
   * dial would be theirs to aim), the counter strictly above
   * AnnounceCounter::last() and this run's high half (our own looped back,
   * an echo through another interface and a replay of ours, from this run
   * or an earlier one, are at or below it -- before our first Announce
   * too), then one signature
   * from the unknown pairs' budget. **The copy started earlier is the one
   * told**: its counter's high half is the lower, so it hears ours above
   * its own; the later one learns it from the handshake that follows. Two
   * copies of one folder started in the same second share the high half,
   * and the sequence of each side's datagrams decides at each hearing --
   * at an equal pace neither may be told until one gets ahead.
   * NetworkManager::onOwnUuidHeard() still drops our own address and port,
   * and dials an address once per run, up to a cap. **Never remembered**:
   * nothing of it reaches the counter memory or the peer tables.
   */
  void ownUuidHeard( const NetworkAddress& announced_address );

  /**
   * @brief An Announce of our own uuid from another installation, its signature checked: our identity is still in use elsewhere.
   *
   * Every one, renewals included, so Core holds its "identity in use" for
   * as long as the other one keeps announcing, and ends it once it stops
   * (Core::onOwnIdentityAnnounced()). A copy's (our key, a counter we
   * never sent) as ownUuidHeard(); **our uuid under another key too**,
   * verified against that key: anyone may sign with a key of their own, so
   * this never starts the state -- only a link that proved its key does --
   * it only keeps alive one already told.
   * @param another_key True when signed by another key than ours; false for a copy of this installation.
   * @param validity_secs The T it declares, as sent: the receiver clamps it.
   */
  void ownIdentityAnnounced( bool another_key, quint32 validity_secs );

  /**
   * @brief An Announce passed every check this class makes before Core -- for Core's lease table, every one, renewals included.
   *
   * interfaceClass is left at Other: NetworkManager, which knows the
   * interfaces, fills it in before it goes on (NetworkManager::announceHeard()).
   */
  void announceAccepted( const HeardAnnounce& heard );

  /**
   * @brief A Bye verified under signing_key -- one of the keys heard for that uuid, which is not yet saying it is the pinned one.
   *
   * **Core re-checks the key**: this thread holds no pins, so a forger who
   * announced the uuid under its own key can sign a Bye that verifies
   * here; only Core can tell whose it is.
   */
  void byeAccepted( const QUuid& uuid, quint64 counter, const QByteArray& signing_key );

  /**
   * @brief A discovery datagram of a BeeBEEP under another network password: our shape, a seal that did not open or the form our key does not take.
   *
   * On any network: whether the network is one where this is worth saying is NetworkManager's to judge.
   * @param sender_address Where it came from (unsigned: a hint, never a claim).
   * @param interface_index The local interface it arrived on.
   */
  void otherPasswordHeard( const QHostAddress& sender_address, int interface_index );

private:
  /**
   * @struct PendingAnswer
   * @brief A newcomer's answer waiting for its random delay.
   */
  struct PendingAnswer
  {
    QUuid uuid;
    QByteArray signingKey;
    QHostAddress address;
    quint16 port{ 0 };
    qint64 dueAtMsecs{ 0 };
    bool withCircles{ false }; /**< Heard where circles count: the answer is the variant carrying ours. */
  };

  [[nodiscard]] bool canSign() const noexcept;
  /** @brief Whether a datagram unpackDatagram() refused is a BeeBEEP's under another network password: a seal that did not open, or the other form with a payload that decodes. */
  [[nodiscard]] bool isOfOtherPassword( const QByteArray& datagram, DiscoveryDatagramRefusal refusal ) const;
  void service();
  void sendAnnounce( const SmartAnnounceSchedule::Due& due );
  [[nodiscard]] QByteArray buildBye();
  void onAnnounceReceived( const QByteArray& payload, const QHostAddress& sender_address, quint16 sender_port, int interface_index,
                           const QHostAddress& destination_address );
  /** @brief An Announce of our own uuid: told as ownUuidHeard() only when a copy of this installation sent it; ownIdentityAnnounced() for a copy and for another key alike. */
  void onOwnUuidAnnounced( const AnnouncePayload& announce, const QHostAddress& sender_address );
  void onByeReceived( const QByteArray& payload );
  [[nodiscard]] bool spendVerify() noexcept;
  void cancelAnswer( const QUuid& uuid, const QByteArray& signing_key );

  const QUuid m_localUuid;
  SmartAnnounceSchedule::MonotonicClock m_clock;
  std::unique_ptr<SigningIdentity> mp_signingIdentity;
  QByteArray m_e2ePublicKey;
  std::optional<AnnounceCounter> m_counter;
  LocalAnnounce m_localAnnounce;
  AnnounceConfig m_config;
  NetworkStats* mp_networkStats{ Q_NULLPTR };

  // One start of the network thread
  bool m_isStarted{ false };
  bool m_isDeparted{ false };     /**< Between depart() and restart(): what arrives is not read either. */
  quint16 m_listenPort{ 0 };
  DiscoveryDatagramKey m_key;
  SmartAnnounceSchedule m_schedule;
  QByteArray m_lastAnnounceDatagram;
  QByteArray m_lastAnnounceWithCircles; /**< The same round's variant carrying our circles; empty when we have none. */
  CircleNetworkRule m_circleNetworkRule;
  QByteArray m_departureDatagram; /**< The Bye of a depart(), re-sent once by m_byeRepeatTimer while still departed. */
  QTimer m_byeRepeatTimer;
  QTimer m_dueTimer;              /**< Serves the schedule and the answers between ticks: a burst at ~1 s and an answer inside [0, N/100 s) need finer than a tick. */

  // The receiver
  DiscoveryPeerMemory m_memory;
  int m_heardPeers{ 0 };                 /**< N_local, counted once per tick: the memory can be large under a flood, and N moves slowly. */
  QList<PendingAnswer> m_pendingAnswers; /**< At most one per pair, and only for a pair just verified: bounded like m_memory. */
  SmartUnreachedAnswer m_unreachedAnswer; /**< Which pair heard but never reached gets our Announce back, and when. */
  int m_verifiesLeftThisTick{ 0 };
  bool m_identityInUseShown{ false };        /**< See setIdentityInUseShown(). */
  int m_otherKeyVerifiesLeftThisTick{ 0 };   /**< Our uuid under another key: its own budget, c_otherKeyVerifiesPerTick, refilled on the tick. */
};

// Inline Functions
inline bool PresenceAnnouncer::isStarted() const noexcept { return m_isStarted; }
inline const QByteArray& PresenceAnnouncer::lastAnnounceDatagram( bool with_circles ) const noexcept
{
  return with_circles && !m_lastAnnounceWithCircles.isEmpty() ? m_lastAnnounceWithCircles : m_lastAnnounceDatagram;
}

#endif // MM_PRESENCEANNOUNCER_H
