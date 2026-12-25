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

#ifndef MM_NETWORKMANAGER_H
#define MM_NETWORKMANAGER_H

#include "AnnounceConfig.h"
#include "AnnounceCounter.h"
#include "BonjourBackend.h"
#include "BonjourDiscoverer.h"
#include "Connection.h"
#include "ConnectionTestWayBack.h"
#include "ConnectionSocketConfigStore.h"
#include "DialConfig.h"
#include "NetworkLimitsConfig.h"
#include "OpenFileLimit.h"
#include "DialEndFacts.h"
#include "KeepaliveConfig.h"
#include "KeepaliveSchedule.h"
#include "DialReason.h"
#include "HeardAnnounce.h"
#include "HelloSeal.h"
#include "HostEndpoint.h"
#include "HostToContact.h"
#include "JoinedNetwork.h"
#include "OwnAnnounceScope.h"
#include "KnownAddressRetention.h"
#include "IdentityInUseKind.h"
#include "ListedHostsPolicy.h"
#include "LocalAnnounce.h"
#include "NetworkBroadcaster.h"
#include "NetworkDefaults.h"
#include "NetworkMulticaster.h"
#include "NetworkPasswordKeys.h"
#include "NetworkServer.h"
#include "NetworkStartProblem.h"
#include "PeerLink.h"
#include "PresenceAnnouncer.h"
#include "SearchRunProgress.h"
#include "SmartDialer.h"
#include "SmartHelloRefusals.h"
#include "SmartLegacyBeep.h"
#include "SmartLocalNetworkReach.h"
#include "SmartOtherPasswordHosts.h"
#include "SmartNewcomerDials.h"
#include "SmartUnicastAnnounce.h"
#include "SmartSilenceJudge.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QNetworkInterface>
#include <QList>
#include <QSet>
#include <QTimer>
#include <QUuid>

#include <functional>
#include <optional>
#include <utility>

class NetworkStats;
class LinkStaticKeyInterface;
class SecurityManager;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "KnownAddress.h"
  #include "ChatMessageAttachment.h"
  #include "FileTransferRecord.h"
  #include "FileTransferState.h"
  #include "LegacyConnectionSocketConfig.h"
  class LegacyConnection;
  class LegacyInboundSniffer;
  class LegacyManager;
#endif

/**
 * @class NetworkManager
 * @brief Owns every live P2P connection plus the machinery that finds and accepts new ones.
 *
 * Meant to live on its own thread, entirely separate from wherever a user
 * repository (UserManager and friends) lives. NetworkManager never touches
 * a User or a UserManager directly -- see Connection's own class comment on
 * why a single connection cannot resolve identity by itself; the same
 * reasoning applies here at the manager level. When a Connection announces
 * a peer's QUuid, NetworkManager emits identityResolutionRequested() and
 * waits; whoever owns the user repository is expected to answer, eventually
 * and from its own thread, by calling resolveIdentity() back with the
 * userId it resolved (creating one if this is a never-seen-before peer).
 *
 * The Connection* carried by both identityResolutionRequested() and
 * resolveIdentity() is only ever dereferenced on this object's own thread;
 * the far side is expected to treat it as an opaque token -- hold it, pass
 * it back unchanged, never call anything on it. resolveIdentity() itself
 * guards against the connection having already gone away in the meantime
 * before touching it.
 *
 * Deliberately minimal beyond that: no manually managed address list, no
 * retry-offline-users logic. The discovery datagrams are
 * PresenceAnnouncer's: it sends through NetworkBroadcaster and, when
 * active, the multicast transports, reads what they hear, and reports an
 * accepted Announce the same way a Bonjour hit is (onPeerFound()), so the
 * dedup-then-dial logic (attemptConnectionTo()) is shared regardless of
 * which discovery mechanism found the peer -- but multicast, unlike the
 * broadcaster, is never started by start() itself: see
 * startMulticastDiscovery()'s own comment for why it stays a separate,
 * explicit, opt-in action.
 */
class NetworkManager : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the manager; start() must still be called to actually listen and announce.
   * @param security_manager Shared crypto engine, forwarded to every Connection this manager creates.
   * @param static_key This installation's static key, forwarded to every Connection this manager creates. Not owned; must outlive this instance.
   * @param local_private_uuid This host's own persistent identity, forwarded to every Connection so it can announce itself.
   * @param connection_config Per-connection policy, forwarded to every Connection this manager creates.
   * @param parent Optional QObject parent.
   */
  explicit NetworkManager( SecurityManager& security_manager,
                            const LinkStaticKeyInterface& static_key,
                            const QUuid& local_private_uuid,
                            const Connection::Config& connection_config = Connection::Config(),
                            QObject* parent = Q_NULLPTR );

  /**
   * @brief Starts listening for inbound connections and, if possible, announcing this host's presence.
   *
   * `listen_port` is tried in three steps, each only attempted if the
   * previous one failed: the value passed in (typically a caller-persisted
   * "stable" port from a previous run, see ListenPortStore), then
   * defaultListenPort() -- NetworkDefaults::c_listenerPort unless a test
   * changed it (skipped if that is what was already passed in), then
   * finally whatever port the OS hands out. start() still
   * succeeds as soon as any one of the three binds -- what matters is that
   * *some* TCP port is listening, not which one; listeningStarted() reports
   * whichever one actually won so a caller can persist it for next time.
   * `broadcast_port` is a hard constraint in a different sense: if it
   * cannot be bound, this instance simply will not broadcast or discover
   * peers that way (still reachable by a peer that already knows its
   * address, and still able to dial out itself) -- but that alone never
   * fails start() either, since a listener with no discovery is still a
   * working, if less convenient, instance.
   * @param listen_port Preferred TCP port for NetworkServer to bind; 0 picks any available port outright.
   * @param broadcast_port UDP port for NetworkBroadcaster's discovery protocol.
   * With a network password set, its keys are derived first (one PBKDF2,
   * NetworkPasswordKeys), before anything listens: a failed derivation
   * fails start(), never a fallback to clear.
   * A start while already listening changes nothing and returns true.
   * @return True unless the network password's keys could not be derived or no TCP port at all could be bound -- which of the two, lastStartProblem(). A discovery port held by another program is not a failure: true, and lastStartProblem() says DiscoveryPortBusy.
   */
  bool start( quint16 listen_port = NetworkDefaults::c_listenerPort,
              quint16 broadcast_port = NetworkDefaults::c_broadcastPort );

  /** @brief Why the last start() returned false; NetworkStartProblem::None after one that succeeded, or before any. */
  [[nodiscard]] inline NetworkStartProblem lastStartProblem() const noexcept;

  /**
   * @brief The well-known port start() falls back to when `listen_port` is taken -- NetworkDefaults::c_listenerPort unless setDefaultListenPort() changed it.
   */
  [[nodiscard]] inline quint16 defaultListenPort() const noexcept;

  /**
   * @brief Replaces start()'s middle fallback port; only meant for tests, call before start().
   *
   * **Deliberately a test seam, never called in production**: a test of
   * the fallback that occupied the real TCP 6475 itself would fail
   * whenever a real BeeBEEP (this generation or 5.x) was already listening
   * on it on the same machine. With this a test stands in any free
   * OS-assigned port for the well-known default.
   */
  inline void setDefaultListenPort( quint16 port ) noexcept;

  /**
   * @brief Points this manager, and every Connection it creates from now on, at the process-wide counters.
   *
   * **Not owned, and null by default**: counting is off unless somebody
   * hands a collector in (ServiceHost does, from Core's own). Meant to be
   * called before start(); p_network_stats must outlive this manager.
   * @param p_network_stats The shared collector, or nullptr to stop counting.
   */
  void setNetworkStats( NetworkStats* p_network_stats ) noexcept;

  /**
   * @brief Replaces the slow step start() takes when no kept key serves: a test makes it fail as the memory or the library would.
   *
   * Never called by the product. Before start().
   */
  void setMasterKeyDeriverForTesting( NetworkPasswordKeys::MasterKeyDeriver deriver );

  /**
   * @brief Turns peer discovery -- broadcast, multicast, IPv6 announce, Bonjour -- entirely off for this run.
   *
   * **Measurement seam, off by default, never a user setting**: it
   * exists so a star topology can be built deliberately (spokes that
   * only ever know the hub's address) instead of every instance on the
   * machine finding every other one over the real LAN broadcast. A
   * manager with discovery off still listens, still accepts, and still
   * dials whatever address it is given, so it is a working instance in
   * every other respect -- see start()'s own note on a listener with no
   * discovery. Call before start(); calling it afterwards affects
   * nothing already running.
   *
   * @param enabled False to leave broadcaster, multicaster, IPv6 announcer and Bonjour unstarted.
   */
  inline void setDiscoveryEnabled( bool enabled ) noexcept;

  /** @brief Whether this manager announces and listens for announcements -- see setDiscoveryEnabled(). */
  [[nodiscard]] inline bool isDiscoveryEnabled() const noexcept;

  /**
   * @brief Tells the stats collector what one heartbeat tick is nominally worth, for its lateness counter.
   * @param interval_msecs TickManager's own interval; forwarded straight to NetworkStats::setTickIntervalMsecs().
   */
  void setTickIntervalMsecs( int interval_msecs ) noexcept;

  /**
   * @brief Stops listening and announcing, and closes every live connection.
   */
  void stop();

  /**
   * @brief Closes every live connection, but leaves the listener and broadcaster running.
   *
   * Unlike stop(), NetworkServer and NetworkBroadcaster stay active -- meant
   * for "we know the network just disappeared (or is about to)" rather than
   * "the application is shutting down": there is no reason to rebuild the
   * TCP listener, since it listens on QHostAddress::Any and stays valid
   * across a network bounce. Emits peerDisconnected() once for every peer
   * that had a connection ready for use, however many links it had, so
   * whoever tracks online users (Core) learns about every one of them.
   */
  void disconnectAllPeers();

  /**
   * @brief Closes every connection to one peer, if currently tracked, leaving every other connection and the listener/broadcaster untouched.
   *
   * Same safe cleanup sequence as disconnectAllPeers() applied to just the
   * matching connections -- a redundant link still being retired included,
   * with a single peerDisconnected() -- see that method's own doc comment for why
   * `connection->disconnect(this)` runs before `abortConnection()`
   * (abortConnection()'s own disconnected()/abortRequest() emission is not
   * reliably synchronous, so without this a reentrant onConnectionClosed()
   * could double-emit peerDisconnected() for the same connection). A no-op
   * if user_id names no currently tracked connection.
   * @param user_id Numeric id of the peer to disconnect.
   */
  void disconnectPeer( VNumber user_id );

  /**
   * @brief Closes every link to user_id with a Bye carrying reason -- Core::closePeerLinksRequested().
   *
   * **Graceful, unlike disconnectPeer()**: each link sends its Bye and
   * closes once it is written, so the peer reads why; peerDisconnected()
   * follows when the last one is gone, as for any link that goes away. A
   * link already on its way out is left as it is. A no-op for a peer with
   * no link.
   * @param user_id The peer.
   * @param reason What the Bye says.
   * @param only_key Only the links that proved this key; empty: every one.
   */
  void closePeerLinks( VNumber user_id, LinkByeReason reason, const QByteArray& only_key = QByteArray() );

  /**
   * @brief One immediate Announce, through the schedule's cooldown -- the "search users" action (Core::broadcastRequested()).
   *
   * When it leaves, our own block of addresses hears it by unicast too, as
   * far as distance says (startOwnSubnetRun()). With the legacy bridge,
   * the old `BEE-BEEP` datagram goes with it, deferred or not
   * (onNewHereAnnounced()).
   * @param distance How far the unicast run looks: Near is our own /24.
   * @param ask The search it is for, said back by searchRunProgressed().
   */
  void requestBroadcast( SearchDistance distance = SearchDistance::Near, quint32 ask = 0 );

  /**
   * @brief Whoever searches stopped the search: no address around ours nor of a hosts file's subnet is asked any more.
   *
   * The saved addresses go on: they are who we know, not a search, and
   * Core dials them once they were announced to. Nothing is reported.
   */
  void stopSearch();

  /**
   * @brief Reports whether start() has succeeded and stop() has not been called since.
   */
  [[nodiscard]] bool isActive() const noexcept;

  /**
   * @brief Returns how many connections (of any state: connecting, handshaking, ready) are currently tracked.
   */
  /** @brief Connections forgotten here whose close still waits for the peer's end after our Bye (releaseConnection()). */
  [[nodiscard]] inline int lingeringConnectionCount() const noexcept { return static_cast<int>( m_lingeringConnections.size() ); }
  [[nodiscard]] int connectionCount() const noexcept;

  /**
   * @brief Returns the TCP port actually bound by start().
   * @return The bound port, or 0 if not currently active.
   */
  [[nodiscard]] inline quint16 listenPort() const noexcept;

  /**
   * @brief Every address/host:port pair currently blockAddress()-blocked, in call order.
   */
  [[nodiscard]] QList<NetworkAddress> blockedAddresses() const;

  /**
   * @brief Reports whether this instance is currently announcing itself and listening for peer discovery.
   *
   * Unlike the TCP listener, the UDP discovery port is a hard constraint:
   * if it cannot be bound, start() still succeeds (this instance is
   * reachable by a peer that already knows its address, and can still dial
   * out itself), it simply will not be found via broadcast and will not
   * find anyone else that way either.
   */
  [[nodiscard]] bool isBroadcasting() const noexcept;

  /**
   * @brief Reports whether NetworkMulticaster is currently active -- see startMulticastDiscovery().
   */
  [[nodiscard]] bool isMulticasting() const noexcept;

  /** @brief Reports whether this instance is publishing itself and browsing over Bonjour -- see setBonjourEnabled(). */
  [[nodiscard]] bool isBonjourActive() const noexcept;

  /** @brief Reports whether the automatic IPv6 multicast announce start() runs when IPv6 is preferred is bound -- see setPreferIPv6(). */
  [[nodiscard]] bool isAnnouncingOverIPv6() const noexcept;

  /**
   * @brief Sends a Message to a specific already-identified peer.
   *
   * **Never over a connection on its way out**: a losing duplicate
   * (m_closingConnections) or one the peer already sent a Bye on is
   * skipped, since the peer drops every frame it reads after that Bye. A
   * link being retired (m_retiringConnections) is used only while no other
   * link to the peer is usable.
   * @param user_id Numeric id of the destination peer.
   * @param message Message to send.
   * @param link_id The link Core chose (PeerLinkTable::primaryLinkId()); 0, or a link no longer usable, lets this manager pick any usable link to the peer.
   * @param send_class_hint The sender's in-process class wish for the link's send scheduler (Connection::sendMessage()); a legacy link ignores it.
   * @param only_key Only over a link that proved this key, whichever it is then: what is bound to one key must never reach another's link. Empty: any.
   * @return True if a ready connection to that peer was found and the message was sent successfully.
   */
  bool sendMessage( VNumber user_id, const Message& message, quint64 link_id = 0, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt,
                    const QByteArray& only_key = QByteArray() );

  /**
   * @brief Closes one link to a peer at once, without a Bye, as if its path had died -- console close_link, for testing failover on a machine with a single interface.
   *
   * Reported like any link that goes away: linkDown(), and
   * peerDisconnected() only if no other link to the peer is left. A no-op
   * for an unknown link.
   */
  void closeLink( VNumber user_id, quint64 link_id );

  /**
   * @brief Runs our own probe of user_id because a group's member asked us to ("please check X").
   *
   * Called by Core once SmartPeerCheck's jitter is up. **Facts at the
   * moment it acts**, not when the hint arrived: nothing is done if
   * anything was read from user_id within hintRecentReadMsecs, or if one
   * of its links already has a question open or sits on an interface in
   * "connection problems" -- each counted as an ignored hint. Otherwise
   * every usable link to it gets ConnectionSocket::probeNow(): judged by
   * SmartSilenceJudge with our own witnesses, reported, if at all, like
   * any probe on send -- and **never confirmed into a hint of ours** (no
   * cascade). A peer with no usable native link is a no-op.
   */
  void checkPeer( VNumber user_id );

  /**
   * @brief A phone's background wake (Core::onBackgroundWake()): a Ping on every usable link now, and after probe_msecs each one whose Pong has not come is closed as dead; then backgroundWakeProbesSettled() -- at once when every link answered sooner.
   *
   * **No witnesses and no deadSilenceMsecs**: after a sleep the CPU is
   * held for seconds only, and the question is whether the link survived
   * the sleep, not whether the network is well -- the peer's own Pong is
   * the one answer. A Ping on a link the peer already closed usually fails
   * at once, and that link goes by itself.
   */
  void probeLinksAtWake( int probe_msecs );

  /**
   * @brief dialsSettled() once no dial of ours is in flight: at once when none is, else when the last one ends, whichever way.
   *
   * What a phone's wake waits for before it lets the CPU sleep
   * (Core::onBackgroundWake()). A dial queued for later is not waited for:
   * its turn may be minutes away. One answer per call; a second call
   * before it is the same answer.
   */
  void reportWhenDialsSettle();

  /**
   * @brief Whether user_id is heard in broadcast right now (Core::heardInBroadcastChanged()): its links idle at the heard pace while it is.
   *
   * Kept here and handed to each of its links every tick
   * (ConnectionSocket::setHeardInBroadcast()), so a link that comes up
   * after the word arrived gets it too. Bounded by Core's user rows: an id
   * is removed when Core says it is no longer heard.
   */
  void setHeardInBroadcast( VNumber user_id, bool is_heard );

  /**
   * @brief The probe on silence: user_id's Broadcast claim expired while it has a link -- every usable native link to it gets ConnectionSocket::probeOnSilence().
   *
   * Core decided it (Core::probeOnSilenceRequested()); this acts on the
   * links there are when it arrives -- none left is a no-op. Bluetooth
   * links are not probed: they have their own keepalive, and the lease is
   * the LAN's.
   */
  void probeOnSilence( VNumber user_id );

  /**
   * @brief Points every future Connection at store for its keepalive numbers; until this is called, m_connectionConfig's own are used.
   * @param store Owned by the caller (ServiceHost) and outliving this manager; thread-safe by construction.
   */
  void setConnectionConfigStore( ConnectionSocketConfigStore* store );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Turns on the bridge to old BeeBEEP 5.x peers; call before start(), at most once.
   *
   * From then on every inbound descriptor is first judged by a
   * LegacyInboundSniffer, the discovery sockets also send and parse the
   * old `BEE-BEEP` datagram, and a LegacyManager child serves the legacy
   * peers. Its peers reach Core through this manager's own newMessage(),
   * peerConnected() and peerDisconnected(), and sendMessage()/
   * disconnectPeer()/disconnectAllPeers() reach them too; only identity
   * resolution has a signal pair of its own, legacyIdentityResolutionRequested()/
   * resolveLegacyIdentity().
   * @param config Local HELLO, network password and timing for every legacy connection; the listener port is filled in by start().
   * @param default_group_uuid BEEP's group uuid (the native default chat).
   * @param database_path `beelegacy.db`, opened by start() on this manager's thread; empty keeps the bridge's directory in memory only.
   * @param file_transfer_download_folder_path The download folder: the legacy file transfer engine writes a file's partial there, beside the file it becomes (a voice note downloads into memory).
   * @param database_password The password beebeep.db was opened with.
   * @param address_retention The rules the bridge's remembered addresses are judged by when `beelegacy.db` opens; unset keeps them all.
   * @param address_retention_now The present time those ages are counted to.
   */
  void enableLegacyBridge( const LegacyConnectionSocketConfig& config, const QUuid& default_group_uuid,
                           const QString& database_path = QString(), const QByteArray& database_password = QByteArray(),
                           const QString& file_transfer_download_folder_path = QString(),
                           const std::optional<KnownAddressRetention>& address_retention = std::nullopt,
                           const QDateTime& address_retention_now = QDateTime() );

  /** @brief Another download folder chosen: the legacy engine's downloads not started yet go there; nothing while the bridge is not enabled. */
  void setLegacyDownloadFolder( const QString& download_folder_path );

  /** @return The legacy side, or Q_NULLPTR while the bridge is not enabled. */
  [[nodiscard]] inline LegacyManager* legacyManager() const noexcept { return mp_legacyManager; }

  /** @brief The accepted descriptors the legacy bridge's sniffer is still judging; 0 without it. For the tests and the counters. */
  [[nodiscard]] int legacyInboundPendingCount() const;
#endif

  // Dialing

  /** @brief The dial parameters in force -- see setDialConfig(). */
  [[nodiscard]] const DialConfig& dialConfig() const noexcept;

  /** @brief Dials SmartDialer let through and that have not ended yet -- always the outbound connections neither handshaked nor already failed. */
  [[nodiscard]] int dialsInFlight() const noexcept;

  /** @brief Dial requests waiting in SmartDialer's queue. */
  [[nodiscard]] int dialQueueDepth() const noexcept;

public slots:
  /**
   * @brief Advances PresenceAnnouncer's and every live Connection's own tick-driven bookkeeping.
   */
  void onTickEvent();

  /**
   * @brief Joins the well-known multicast group and sends the last Announce there -- explicit, on-demand only, never called by start() itself.
   *
   * Meant to be connected (AutoConnection) to Core::multicastSearchRequested(),
   * the same request-only-in-one-direction pattern already used for
   * bluetoothSearchRequested()/'BluetoothManager::startSearching()' -- e.g. a
   * "Search users" UI action for the multicast discovery mechanism
   * specifically. A no-op if this manager itself is not currently active()
   * (no TCP listen port yet to announce). While the search runs, every
   * Announce and Bye goes to the group too; asked again, it is one
   * immediate Announce, like requestBroadcast(). Under `AnnounceOnlyToListed`
   * (setListedHostsPolicy()) no group is joined: only that Announce, which
   * reaches the listed hosts by unicast.
   * @param multicast_port UDP port for NetworkMulticaster's discovery protocol; overridable (0 = any available port) so a hermetic test doesn't need the real well-known port.
   * @param group_address The multicast group to join and announce to.
   */
  void startMulticastDiscovery( quint16 multicast_port = NetworkDefaults::c_broadcastPort,
                                 const QHostAddress& group_address = QHostAddress( QLatin1String( NetworkDefaults::c_multicastGroupAddress ) ) );

  /**
   * @brief Leaves the multicast group and closes NetworkMulticaster's socket.
   *
   * Meant to be connected (AutoConnection) to Core::multicastSearchStopRequested().
   * Already-established connections (however they were originally found)
   * are unaffected.
   */
  void stopMulticastDiscovery();

  /** @brief While the local network is refused, asks the system again at once (BonjourDiscoverer::retryNow()): the person may have just allowed it. */
  void recheckLocalNetwork();

  /**
   * @brief Turns Bonjour discovery (BonjourDiscoverer) on or off -- Core's `Network/UseBonjour`.
   *
   * Unlike multicast, not a search: while enabled and listening, this
   * installation stays published and browsing, since the system's DNS-SD
   * daemon does the work. Remembered before start(), which then starts it;
   * a platform without a Bonjour backend just stays inactive.
   */
  void setBonjourEnabled( bool enabled );

  /**
   * @brief Sets whether IPv6 is preferred over IPv4 for a peer reachable over both -- Core's `Network/PreferIPv6`.
   *
   * Used from the next decision on: the next retire proposal
   * (RedundantLinkSelector) and the next Bonjour address lookup. Links
   * already open are left alone. **The IPv6 announce waits for the next
   * start()**: while preferred, start() also announces over IPv6 multicast
   * (NetworkMulticaster::startMulticastingIPv6()) next to the IPv4 subnet
   * broadcast, and requestBroadcast() repeats both, since IPv6 has no
   * broadcast of its own.
   */
  void setPreferIPv6( bool prefer_ipv6 );

  /**
   * @brief Answers a pending identityResolutionRequested(), bringing the connection online.
   *
   * A no-op if connection is no longer one of this manager's live
   * connections (it may have disconnected while the answer was in transit).
   *
   * The userId a caller resolves for a given QUuid is expected to be
   * permanent: a peer's QUuid never changes even if its display name does
   * (see LocalIdentity.h), so a peer_uuid already known under a different
   * profile must resolve to that same existing userId, with only the
   * profile updated -- not a new user, which would look like losing track
   * of a peer just because they changed their nickname while offline.
   * NetworkManager itself never checks this; it only ever compares userId
   * values it has already been handed (see the deduplication in this
   * method's own implementation).
   *
   * **Two limits refuse a resolved link** with a Bye (LinkByeReason::
   * LinkLimitReached): one not proving its user's pinned key, past
   * `maxOtherKeyLinksPerUser` such links of that user; one not always
   * admitted, past maxIdentifiedLinks() identified links in all.
   *
   * @param connection The exact Connection* previously carried by identityResolutionRequested().
   * @param user_id The resolved numeric identity for that connection's peer, or ID_INVALID to reject it.
   * @param proves_pinned_key Whether the link proves the key pinned for user_id: never counted against its ceiling.
   * @param always_admitted Whether the link proves the pin of a Contact or of a Verified person: never refused by the total (Core::isAlwaysAdmitted()).
   */
  void resolveIdentity( Connection* connection, VNumber user_id, bool proves_pinned_key = true, bool always_admitted = true );

  /** @brief Answers a pending identityResolutionRequested() for a peer presenting this installation's identity under another key, or a copy of it under another run id: a Bye saying so, then identityInUseSeen() with where it is. */
  void refuseIdentityInUse( Connection* connection, const QByteArray& token, IdentityInUseKind kind = IdentityInUseKind::OtherKey );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief resolveIdentity()'s counterpart for a LegacyConnection, answering legacyIdentityResolutionRequested(). */
  void resolveLegacyIdentity( LegacyConnection* connection, VNumber user_id );

  /** @brief Core::legacyFileOffered(), handed to the legacy file transfer engine, queued from Core before the announcing message; logged and dropped while the engine is not running. */
  void registerLegacyFileOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const ChatMessageAttachment& attachment );
  /** @brief LegacyFileTransferServer::registerVoiceOffer() on this thread: a voice note offered to a 5.x, as its WAV (wav_sha256 given) or as recorded. Core::legacyVoiceOffered()'s slot. */
  void registerLegacyVoiceOffer( const QUuid& message_id, const QUuid& peer_uuid, const ChatMessageAttachment& attachment, qint64 wav_size, const QByteArray& wav_sha256 );

  /** @brief Answers legacyFileReceivedInMemory(): kept, the 5.x's last chunk is confirmed; not kept, its transfer fails (LegacyFileTransferServer::settleReceivedInMemory()). */
  void settleLegacyFileReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, bool kept );

  /** @brief Answers legacyFileUploadBytesRequested() with the vault's bytes (empty: none), handed to the legacy file transfer engine (LegacyFileTransferServer::grantUploadBytes()). */
  void grantLegacyFileUploadBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );

  /** @brief Core::legacyAccountAnnounced(), handed to the bridge's directory (LegacyManager::noteNativeAccount()); dropped while the bridge is not enabled. */
  void noteNativeAccount( const QUuid& peer_uuid, const QString& account_name, const QString& domain_name );

  /** @brief Core::legacyUserNamed(), handed to the bridge's directory (LegacyManager::noteUserName()); dropped while the bridge is not enabled. */
  void noteLegacyUserName( const QUuid& user_uuid, const QString& name );

  /** @brief Core::legacyPeerProvenNative(), handed to the bridge's directory (LegacyManager::noteNativePeer()); dropped while the bridge is not enabled. A direct handshake is noted here on its own (onConnectionIdentityAnnounced()). */
  void noteNativePeer( const QUuid& peer_uuid );

  /**
   * @brief Core::legacyLinkCloseRequested(): every bridge connection presenting peer_uuid is closed (LegacyManager::closeEverythingWith()).
   *
   * peerDisconnected() only for a user left with no ready native
   * connection: closing the bridge's link must not take offline a peer
   * this side still reaches natively.
   */
  void closeLegacyLinksOf( const QUuid& peer_uuid );

  /**
   * @brief Dials network_address with the old protocol, and remembers it speaks it, so connectToAddress() will too.
   *
   * Meant for Core::legacyConnectRequested(), an address saved by the
   * bridge (legacyKnownAddressesLoaded()) that passed Core's filters. A
   * no-op while the bridge is not enabled. If the address turns
   * out not to complete an old HELLO (see
   * LegacyManager::outboundHandshakeRefused()), it is forgotten as legacy
   * and dialed natively once -- unless last_declared, the circles its peer
   * last declared, shares none of ours: then the old client refused us out
   * of its sight (LegacyManager::linkEndedOutOfSight()).
   */
  void connectToLegacyAddress( const NetworkAddress& network_address, const CircleList& last_declared = CircleList() );
#endif

  /**
   * @brief Attempts an outbound connection to network_address, e.g. one reported by a peer's own gossip.
   *
   * Same dedup-then-dial logic onPeerFound() already applies to a
   * NetworkBroadcaster discovery hit (see hasConnectionTo()) -- a no-op
   * if already connected/connecting to network_address. Meant to be
   * connected (AutoConnection) to Core::directConnectRequested(). With
   * the legacy bridge, an address known to speak the old protocol is
   * dialed that way instead, and a native dial that reaches a listener
   * but never gets a handshake back is retried once with the old
   * protocol (onConnectionClosed()).
   * @param network_address The address to dial.
   * @param reason What kind of dial the caller has (DialReason); a direct call with no reason is a manual one.
   */
  void connectToAddress( const NetworkAddress& network_address, DialReason reason = DialReason::Manual, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief Dials a host given by address or by name: a name is looked up first, off this thread's back, and its address dialed as connectToAddress() would.
   *
   * Among the addresses a name resolves to, SmartHostAddressChoice picks
   * one: the preferred family first, and never this installation itself
   * (a name of this machine on our own listening port is skipped, not
   * dialed). Our last Announce goes to the host's default discovery port
   * at the same time (announceTo()), so the other side can dial back when
   * the dial cannot get through. The name rides with the dial: the Connection records it
   * (Connection::dialedHostName()), so Core saves it with the address
   * and the next start looks it up again. A name that resolves to nothing
   * usable is reported once as hostNotFound(). Meant to be connected
   * (AutoConnection) to Core::hostConnectRequested().
   * @param endpoint The host as written; a port of 0 means the default listening port.
   * @param reason What kind of dial the caller has; a direct call with no reason is a manual one.
   */
  void connectToHost( const HostEndpoint& endpoint, DialReason reason = DialReason::Manual );

  /**
   * @brief Dials host for a connection test: once, at once, and reports every fact the test needs -- meant to be connected to Core::connectionTestDialRequested().
   *
   * The name is looked up (connectionTestLookedUp(), always emitted, for an
   * address too), then the address is refused at the same doors as any dial
   * (connectionTestDialRefused()), found already linked
   * (connectionTestAlreadyConnected(), or connectionTestLegacyAnswered() for
   * a 5.x peer the bridge already holds), or dialed. The dial then ends in
   * connectionTestDialed() once its peer is resolved, or in
   * connectionTestDialEnded() -- after the legacy bridge's old HELLO, when the
   * native one reached a listener but got no handshake
   * (connectionTestLegacyRetrying(), then connectionTestLegacyAnswered() or
   * connectionTestDialEnded()) -- or in connectionTestLegacyWithheld() when a
   * network password forbids that old HELLO.
   *
   * **Outside SmartDialer, deliberately**: no queue, no retry, no backoff,
   * and nothing learned for the prefix memory -- the dialer's whole job is
   * when and how often to retry, and a test wants neither; a test's verdict
   * must not teach the dialer that a prefix is filtered. **No Announce goes
   * with it** either (connectToHost() sends one): the test is about this
   * dial, and an Announce could make the other side dial back and hide
   * what the test is looking for.
   * @param test_id The test's id, carried by every signal this dial emits.
   * @param endpoint The host as written; a port of 0 means the default listening port.
   */
  void startConnectionTestDial( const QUuid& test_id, const HostEndpoint& endpoint );

  /**
   * @brief Closes the link a connection test dialed, with Bye( LinkClosed ): the test is over and leaves nothing behind.
   *
   * A no-op when the test dialed nothing (the peer was already linked) or
   * its link is already gone.
   * @param test_id The test, as startConnectionTestDial() took it.
   */
  void endConnectionTestLink( const QUuid& test_id );

  /**
   * @brief Tries one plain TCP connection to network_address for a connection test's way back, and reports how it went in wayBackProbed().
   *
   * Closed as soon as it connects: what is tested is the path to the
   * requester's listener, not a second link (a handshake would make one).
   * Refused at once, as NotTried, for an address this node refuses links
   * with (blocked, or off the administrator's list).
   * @param test_id The test the requester named, carried back by wayBackProbed().
   * @param network_address The requester's host as this node sees it, and the listening port its Hello declared.
   * @param timeout_msecs How long silence may last before it counts as NoAnswer.
   */
  void probeWayBack( const QUuid& test_id, const NetworkAddress& network_address, int timeout_msecs );

  /**
   * @brief Takes the hosts beehosts.ini names for a first contact; contacted at start() and at every restartPresence().
   *
   * Meant to be called before start(), like blockAddress() for the file's
   * blocks. A `tcp` host is dialed (connectToHost(), DialReason::KnownAddress),
   * and sent our Announce on the default discovery port at the same time.
   * A `udp` host is looked up and then sent every Announce that asks to be
   * dialed -- the start burst's, a restart's -- straight to its discovery
   * port, the same datagram the LAN hears; never a renewal, since the
   * connection the answer opens keeps the peer's presence from there.
   * **Never ourselves**: an address of this machine on our own discovery
   * port is left out, so one file can be copied to every computer it
   * lists. With discovery off (setDiscoveryEnabled()) a `udp` host is left
   * alone: there is no Announce to send it. A subnet line is announced to
   * address by address with every "new here" Announce (startSubnetLinesRun()).
   * @param hosts The hosts in the file's order.
   */
  void setHostsToContact( const QList<HostToContact>& hosts );

  /**
   * @brief The addresses the person added (Core::addedHostsChanged()), contacted as the file's lines are; also while running.
   *
   * What is new here is contacted by whoever adds it: this only keeps the
   * list for the next start, change of network and search. Its networks
   * wait unasked while the administrator does not allow them
   * (ListedHostsPolicy::asksAddedNetworks()).
   */
  void setAddedHosts( const QList<HostToContact>& hosts );

  /**
   * @brief Announces to every address of one network, at once and to nothing else: the search of a network just added.
   *
   * A round of its own: whoever was asked a moment ago is asked again.
   * Joined to a run of networks going on, it lengthens it.
   * @param network A subnet.
   * @param ask The search it is for, as requestBroadcast()'s.
   */
  void searchOneNetwork( const HostToContact& network, quint32 ask );

  /**
   * @brief Takes the administrator's `[HostsFile]` switches and list; meant to be called before start(), like setHostsToContact().
   *
   * Under `AcceptOnlyFromListed` a link with an address off the list is
   * refused at every door -- an inbound connection where a blocked one is,
   * every dial whatever its reason (a manual one says so,
   * manualDialRefused()), the legacy bridge's alike -- and a discovery
   * datagram from such an address is dropped before it is unframed (an old
   * 5.x `BEE-BEEP` is parsed by the discovery socket itself, and its dial
   * refused).
   * Under `AnnounceOnlyToListed` nothing is broadcast or multicast (no
   * Announce, no Bye, no Bonjour, no legacy `BEE-BEEP`), and the "new here"
   * Announces reach the listed host and subnet lines by unicast only. Under
   * either, no unicast Announce goes to an address off the list (see
   * ListedHostsPolicy). A relay and Bluetooth are not direct links: left
   * alone.
   * @param policy The switches and the administrator's lines; the default allows everything.
   */
  void setListedHostsPolicy( const ListedHostsPolicy& policy );

  /**
   * @brief Takes the networks this machine is on now (LocalNetworks::joinedNetworks()), from Core's thread.
   *
   * Their subnets key the prefix memory; **a different set of network
   * ids is a network change**, and SmartDialer forgets everything it
   * learned. Only a move between two non-empty sets counts: networks
   * without an id yet are left out, and no network at all leaves the
   * baseline where it was.
   */
  void setJoinedNetworks( const QList<JoinedNetwork>& joined_networks );

  /**
   * @brief Whether the UDP discovery socket listens to BeeBEEP 5.x's multicast group now -- the one place that decides.
   *
   * Only under a network password, with the bridge on, on a computer, not
   * dark, not under the administrator's list: a 5.9.2's start goes to
   * the group only, and under a password it cannot read our Announce.
   * Listening only: nothing is written to the group.
   */
  [[nodiscard]] bool listensForLegacyGroup() const;

  /** @brief The interfaces the discovery socket listens to the 5.x group on (empty when listensForLegacyGroup() is false), sorted. */
  [[nodiscard]] QList<int> legacyGroupInterfaces() const;

  /** @brief Takes the lease's parameters in force (Core::announceConfigChanged()); the schedule reads them from its next decision, Bonjour its pauses from the next lost request. */
  void setAnnounceConfig( const AnnounceConfig& announce_config );

  /** @brief Takes what the Announce says of the local profile (Core::localAnnounceChanged()); a change is announced at once, through the cooldown. */
  void setLocalAnnounce( const LocalAnnounce& local_announce );

  /** @brief Who is behind each Announce id our linked peers told us (Core::announceBindingsChanged()): a dial of a bound id is aimed at its uuid. */
  void setAnnounceBindings( const QHash<QByteArray, QUuid>& bindings );

  /** @brief The Announce start burst again (Core::presenceRestartRequested(): a resume, the network back). A change of our own addresses does the same, from setJoinedNetworks(). */
  /**
   * @brief Takes the saved addresses of known peers and announces to them by unicast at every round (a start, a restart, a search).
   *
   * Connected to Core::savedAddressesAnnounceRequested(). The round in
   * progress gets them at once when our Announce is already out. A row
   * with a host name is looked up first. Datagrams only: whoever hears
   * one dials back, and Core dials the rows nobody answered after its wait
   * -- the rows no Announce can reach are named at once in
   * savedAddressesNotAnnounced(), and Core dials them without waiting.
   * @param rows The rows Core filtered (a known peer, not blocked).
   */
  void announceToSavedAddresses( const QList<KnownAddress>& rows );

  void restartPresence();

  /**
   * @brief Opens again the sockets that wait for others -- the TCP listener, the discovery ports, Bonjour -- when a mobile app comes back to the front (Core::listenersReopenRequested()).
   *
   * **Deliberately unconditional**: iOS may reclaim a suspended app's
   * listening sockets and breaks its link to the Bonjour daemon, and
   * neither shows from here (the listener still says it listens). Closing
   * and opening them again costs a few binds; a live connection is its own
   * socket and is not touched. The listener takes the port it had first,
   * then start()'s fallbacks: a new port is reported by listeningStarted(),
   * as at a start. Nothing is announced here: the search that follows
   * (requestBroadcast()) does that.
   */
  void reopenListeners();

  /**
   * @brief The Bye pair, now (Core::departureRequested(): the OS is about to suspend); then dark until returnPresence().
   *
   * **Deliberately dark, not only quiet**: the Bye tells every peer this
   * installation is gone, and a system asleep may still wake in the dark
   * for minutes (macOS's DarkWake) with the network up and no resume. So
   * the listener closes (the 5.x file port with it, under the legacy
   * bridge), Bonjour stops and every dial is refused (isWorthDialing())
   * until returnPresence(); a datagram heard meanwhile dials nobody. The
   * connections themselves go with disconnectAllPeers().
   * @param done Called once the first Bye is written, or at once when there is none to write
   * (not started, no identity to sign with): whoever holds the sleep for it may let go.
   */
  void departPresence( const std::function<void()>& done );

  /**
   * @brief Undoes departPresence()'s dark (Core::presenceReturnRequested(): the resume): the listener, Bonjour and dials back; nothing announced here.
   *
   * A no-op unless dark. The Announce start burst is restartPresence()'s,
   * asked separately once the network is there.
   */
  void returnPresence();

  /** @brief Between departPresence() and returnPresence(): nothing listens, nothing is dialed. */
  [[nodiscard]] inline bool isDark() const noexcept;

  /** @brief Whether the TCP listener accepts now: false before start(), after stop(), and while dark (isDark()). */
  /**
   * @brief Whether an Announce from host, sent from source_port and heard on our socket of arrival_port, is answered by unicast to its source.
   *
   * A datagram's source is whatever its sender writes: answering any would aim
   * every BeeBEEP's answer wherever a forger says. So a source is answered
   * only on a network we joined, and there only from the port it arrived on
   * (each discovery socket sends from the port it listens on); or, at its
   * own port, when a hosts-to-contact line names it -- an address, a name by
   * its latest lookup, a subnet -- since a listed host may sit behind a NAT
   * that rewrites its port.
   */
  [[nodiscard]] bool answersAnnounceFrom( const QHostAddress& host, quint16 source_port, quint16 arrival_port ) const;

  [[nodiscard]] bool isListening() const;

  /**
   * @brief Takes the dial parameters in force (Core::dialConfigChanged()), for the dials made after this call.
   * @param dial_config The new values, already validated (DialConfigStore::clampAndWarn()).
   */
  void setDialConfig( const DialConfig& dial_config );

  /**
   * @brief Takes the link limits in force (Core::networkLimitsConfigChanged()), for the links resolved after this call.
   * @param limits_config The new values, already validated (NetworkLimitsConfigStore::clampAndWarn()).
   */
  void setNetworkLimitsConfig( const NetworkLimitsConfig& limits_config );

  /** @brief The identified links this node holds at most: `maxIdentifiedLinks`, or with 0 a quarter of the open-file limit (OpenFileLimit). */
  [[nodiscard]] int maxIdentifiedLinks() const noexcept;

  /**
   * @brief Takes the keepalive parameters in force (Core::keepaliveConfigChanged()), for the schedule of the next tick on.
   *
   * Only the numbers read live through KeepaliveSchedule come from here --
   * the budget and the callee's base; the rest stay each socket's own
   * snapshot (ConnectionSocketConfigStore).
   * @param keepalive_config The new values, already validated (KeepaliveConfigStore::clampAndWarn()).
   */
  void setKeepaliveConfig( const KeepaliveConfig& keepalive_config );

  /**
   * @brief This tick's keepalive schedule: the handshaked native connections counted, against the budget.
   *
   * **Native TCP only**: a legacy bridge connection and a Bluetooth link
   * are neither counted nor scheduled -- they keep their own timing, and
   * neither lives in m_connections.
   */
  [[nodiscard]] KeepaliveSchedule currentKeepaliveSchedule() const;

  /**
   * @brief Makes this instance permanently refuse both dialing out to and accepting from blocked_address, for the rest of this run.
   *
   * blocked_address.hostPort() == 0 (NetworkAddress::isHostPortValid()'s
   * own "not set" convention) matches the whole host, any port -- a real
   * port instead narrows the block to that exact host:port pair, needed
   * e.g. when several instances under test share one real host address and
   * differ only by listen port (deterministic multi-
   * instance-on-one-machine scenario). Repeatable: each call adds one more
   * blocked entry, never replacing a previous one. Checked by
   * attemptConnectionTo() (refuses to dial) and onIncomingSocketDescriptor()
   * (refuses to accept, closing the connection before any handshake data is
   * ever processed). In-memory only, not persisted -- see
   * Core::blockNetworkAddress()'s own doc comment for scope and the
   * deliberately-deferred follow-on work (subnet matching, persistence,
   * identity-based blocking).
   * @param blocked_address The host (any port) or exact host:port to refuse from now on.
   */
  void blockAddress( const NetworkAddress& blocked_address );

  /**
   * @brief Reverses a previous blockAddress() call for the same host/host:port, if one is currently blocked.
   *
   * Matches by the same tolerant host comparison isAddressBlocked() uses,
   * and requires hostPort() to agree the same way (both "any port" --
   * NetworkAddress::isHostPortValid() false -- or both the same specific
   * port) -- undoes exactly one prior blockAddress() call, never a
   * broader or narrower entry it happens to overlap with. A whole-host
   * block and a separate, more specific host:port block on that same
   * host are two independent entries; unblocking one never touches the
   * other. A no-op, not an error, if nothing currently blocked matches.
   * @param blocked_address The same value (or a tolerant-equivalent host form) originally passed to blockAddress().
   */
  void unblockAddress( const NetworkAddress& blocked_address );

signals:
  /**
   * @brief The master of the network password was derived at this start, none being kept: Core keeps it beside the password.
   * @param master_key NetworkPasswordKeys::deriveMasterKey()'s bytes.
   * @param check NetworkPasswordStore::masterKeyCheck() of the password it was derived from: Core keeps it only for the password it still holds.
   */
  void networkMasterKeyDerived( const QByteArray& master_key, const QByteArray& check );

  /**
   * @brief Emitted once a Connection has proven the peer's persistent QUuid and needs it resolved to a userId.
   * @param peer_uuid The peer's own persistent identity, as its Identity proof carried it.
   * @param peer_static_key The static key the link's handshake proved the peer holds -- Core judges it against the pinned one.
   * @param connection Opaque token identifying which connection this is for; only meaningful when passed back to resolveIdentity().
   * @param peer_run_id The run id the peer's Hello carried (Connection::peerRunId()), empty from a build before it.
   * @param peer_address The address the peer's link comes from: whose pace a new identity spends (SmartNewIdentityPace).
   */
  void identityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, Connection* connection, const QByteArray& peer_run_id,
                                    const QHostAddress& peer_address );

  /** @brief Another installation presents this identity at where (its address): refused here with its token, or told by its Bye (token empty); kind says whether under another key or as a copy of this one. */
  void identityInUseSeen( const QByteArray& token, const QString& where, IdentityInUseKind kind );

  /** @brief PresenceAnnouncer::ownIdsChanged(), passed on: our Announce ids now, per scope, for Core to tell on its links. */
  void ownAnnounceIdsChanged( const QList<OwnAnnounceScope>& scopes );

  /**
   * @brief Emitted for every application Message received from any now-identified peer.
   * @param user_id Numeric id of the sending peer.
   * @param message Decoded Message.
   * @param link_key The E2E key the link it came on proved; empty for one that proves none (a 5.x peer's).
   */
  void newMessage( VNumber user_id, const Message& message, const QByteArray& link_key );

  /**
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize, from any now-identified peer -- see ConnectionSocket::unsupportedMessageTypeReceived()'s own comment for why the connection stays open for this instead of aborting.
   * @param user_id Numeric id of the sending peer.
   * @param raw_type_value The unrecognized type value actually read from the wire.
   */
  void newUnsupportedMessageType( VNumber user_id, qint32 raw_type_value );

  /**
   * @brief Emitted once a connection becomes ready for use.
   * @param user_id Numeric id of the now-connected peer.
   * @param network_address The peer's own NetworkAddress -- genuinely dialable for both connection directions (see ConnectionSocket::processHello()'s HELLO-driven correction for the inbound case), or an invalid one if somehow still unknown.
   * @param was_outbound_dial True if this side dialed out to reach the peer; false if this side merely accepted an inbound connection from it.
   * @param via_discovery True if this installation's own broadcast/multicast discovery (onPeerFound()) is what triggered this connection -- always false for an inbound connection, or one reached via connectToAddress() (manual "+"/gossip-driven). With dialed_for_unicast_announce, it decides whether Core saves the address (Core::persistKnownAddress()).
   * @param dialed_for_queued_messages True for our own dial asked for messages queued toward the peer (Connection::dialedForQueuedMessages()); always false for an inbound connection.
   * @param dialed_host_name The host name our dial looked network_address up from (Connection::dialedHostName()); empty for a dial to an address and for an inbound connection.
   * @param dialed_by_hand True for our own dial the person asked for (Connection::dialedByHand()); always false for an inbound connection.
   * @param dialed_for_unicast_announce True for our discovery dial answering an Announce sent to one of our own addresses (Connection::dialedForUnicastAnnounce()).
   */
  void peerConnected( VNumber user_id, const NetworkAddress& network_address, bool was_outbound_dial, bool via_discovery, bool dialed_for_queued_messages,
                      const QString& dialed_host_name, bool dialed_by_hand, bool dialed_for_unicast_announce );

  /**
   * @brief A later link to a peer already connected became ready: how it came to be, for Core to say whether its address is worth saving.
   *
   * **Deliberately not a second peerConnected()**: the peer is online
   * already. But the link may be the one worth remembering -- the person's
   * own dial that lost the race to the peer's, an inbound one whose
   * address the first link did not save.
   * @param user_id The peer.
   * @param network_address The peer's own address on this link (its listening port).
   * @param via_discovery As peerConnected()'s.
   * @param dialed_for_unicast_announce As peerConnected()'s.
   * @param dialed_host_name As peerConnected()'s.
   * @param dialed_by_hand As peerConnected()'s.
   */
  void peerLinkJoined( VNumber user_id, const NetworkAddress& network_address, bool via_discovery, bool dialed_for_unicast_announce,
                       const QString& dialed_host_name, bool dialed_by_hand );

  /**
   * @brief Emitted once a previously ready connection is gone.
   */
  void peerDisconnected( VNumber user_id );

  /**
   * @brief A link to user_id became ready and stays, described by link -- emitted for the first link before peerConnected(), and for every later one too.
   *
   * Also for a link that negotiated retire will close shortly: it is live
   * until then, and its linkDown() follows.
   */
  void linkUp( VNumber user_id, const PeerLink& link );

  /**
   * @brief A peer of a network we joined opened a link to us and its handshake completed: what a firewall said would not get in did.
   *
   * Only for an accepted TCP link whose peer is on one of our joined
   * subnets and is not this machine (loopback, our own addresses): what
   * FirewallWatcher::noteInboundLink() takes as a fact against a verdict
   * that keeps peers out. Emitted with every such link, after linkUp().
   * @param peer_host The peer's address on the link.
   * @param local_host Ours on the link.
   */
  void inboundLinkUp( const QHostAddress& peer_host, const QHostAddress& local_host );

  /** @brief probeLinksAtWake() is done: asked links were Pinged, closed of them closed for silence. */
  void backgroundWakeProbesSettled( int asked, int closed );

  /** @brief reportWhenDialsSettle()'s answer: no dial of ours is in flight. */
  void dialsSettled();

  /** @brief A link previously reported by linkUp() is gone -- emitted before peerDisconnected() when it was the peer's last one. */
  void linkDown( VNumber user_id, quint64 link_id );

  /** @brief user_id's link ended on its Bye OutOfSight: it does not accept us -- emitted just before that link's linkDown(). */
  void linkRefusedByPeerOutOfSight( VNumber user_id );

  /** @brief An Announce passed every check of this thread, renewals included -- for Core's lease table, which knows whose its id is when a link told. */
  void announceHeard( const HeardAnnounce& heard );

  /** @brief A Bye verified under its own id -- Core reads it as a departure only for an id a link bound. */
  void byeHeard( const QByteArray& id, quint64 counter );

  /**
   * @brief The computers that run BeeBEEP under another network password on a private network changed (SmartOtherPasswordHosts) -- for Core's state.
   * @param hosts Their addresses, the last confirmed first; empty once none is left (also at stop()).
   */
  void otherPasswordHostsChanged( const QStringList& hosts );

  /**
   * @brief The computers heard under our own saved network password, which does not apply now, changed (counted as otherPasswordHostsChanged()'s) -- for Core's Office offer.
   * @param hosts The confirmed hosts, the last confirmed first; in memory only.
   */
  void ownPasswordHostsChanged( const QStringList& hosts );

  /**
   * @brief The system refuses the local network, or no longer does -- for Core's state.
   *
   * Two roads, one state: Bonjour refused by policy (BonjourDiscoverer::isLocalNetworkDenied(), the sign macOS 15 and
   * later give: there every datagram we send still "goes"), or every discovery write refused as unreachable
   * (SmartLocalNetworkReach). On macOS the Local Network permission refused. False again once neither holds, and at stop().
   * @param unreachable True while it is in force.
   */
  void localNetworkUnreachableChanged( bool unreachable );

  /**
   * @brief A connection's end said nobody is at network_address any more (connectionEndFindsNobody()): the lease's claims there are void.
   *
   * A dial we made that found nobody (its dialed address), or an
   * established link that died without a Bye (the peer's listening
   * address, PeerLink::remoteAddress).
   */
  void addressClaimVoided( const NetworkAddress& network_address );

  /**
   * @brief Our attempt toward network_address ended without a handshake, and nothing is held for it any more: no retry queued, no dial in flight.
   *
   * Whatever the reason: a refusal before any socket (a blocked address),
   * the dialer dropping the request (the per-prefix memory, an
   * on-demand-only address, the queue's floor), a queued dial dropped at
   * its re-check, a dial that failed with no retry to follow. Never for a
   * dial we ended ourselves (a stop, a network change). **Unlike
   * addressClaimVoided(), it says nothing about who is there** -- only that
   * we will not reach them ourselves: Core's "heard, not reached"
   * (SmartHeardUnreached) asks a peer for a route on it.
   */
  void dialEndedWithoutHandshake( const NetworkAddress& network_address );

  /**
   * @brief A dial toward network_address failed on the wire with no retry to follow -- refused, unreachable, timed out, closed before the hello -- never a refusal of ours.
   *
   * The subset of dialEndedWithoutHandshake() that says something about
   * the other side: Core warns once per peer per start that it hears a
   * peer it cannot connect to; the announcer answers that id's renewals
   * (SmartUnreachedAnswer).
   * @param outcome dialOutcomeName() of how it ended.
   */
  void dialFailedOnTheWire( const NetworkAddress& network_address, const QString& outcome );

  /**
   * @brief A dial the user asked for (DialReason::Manual) failed until its backoff reached the cap: the address is on-demand only from now on.
   *
   * **Said, not silent**: a manual "+" that stops being retried must be visible
   * to whoever asked for it.
   */
  void manualDialGaveUp( const NetworkAddress& network_address );

  /**
   * @brief A host name connectToHost() was asked for resolved to network_address, which is dialed next.
   * @param host_name The name as it was written.
   * @param network_address The address chosen among the lookup's, with the port to dial.
   * @param reason The reason the dial was asked for.
   */
  void hostLookedUp( const QString& host_name, const NetworkAddress& network_address, DialReason reason );

  /**
   * @brief An attempt of a dial the user asked for (DialReason::Manual) ended without a handshake; the retries go on.
   *
   * **Every attempt, not only the last**: manualDialGaveUp() comes after the
   * whole backoff, a quarter of an hour, while the person who asked looks
   * at the screen now -- "no answer yet" is what they need to read.
   */
  void manualDialUnanswered( const NetworkAddress& network_address );

  /**
   * @brief A dial the user asked for (DialReason::Manual) was not made: the administrator allows links only with the addresses of a list, and network_address is not on it.
   *
   * Nothing was dialed and nothing will be; for a host name, hostLookedUp()
   * came first with the same address.
   */
  void manualDialRefused( const NetworkAddress& network_address );

  /**
   * @brief A host name connectToHost() was asked for resolved to no address it could use -- unknown, unreachable, or only this installation.
   * @param host_name The name as it was written.
   * @param reason The reason the dial was asked for; DialReason::Manual is the user waiting for an answer.
   */
  void hostNotFound( const QString& host_name, DialReason reason );

  /**
   * @brief A connection test's host was looked up (or was an address): what it resolved to and what is dialed.
   * @param test_id The test.
   * @param addresses Every address the name resolved to; the address itself for a literal one; empty when nothing was found.
   * @param chosen The address dialed next, with its port; invalid when there is nothing to dial.
   * @param is_this_device chosen (or, when chosen is invalid, every address found) is this machine itself.
   */
  void connectionTestLookedUp( const QUuid& test_id, const QList<QHostAddress>& addresses, const NetworkAddress& chosen, bool is_this_device );

  /** @brief A connection test's address was not dialed: is_blocked, the person blocked it; else the administrator's list leaves it out. */
  void connectionTestDialRefused( const QUuid& test_id, bool is_blocked );

  /** @brief A connection test found a ready link at its address already: the request rides on it (user_id, link_id). Nothing was dialed. */
  void connectionTestAlreadyConnected( const QUuid& test_id, VNumber user_id, quint64 link_id );

  /**
   * @brief A connection test's dial reached a handshake and its peer was resolved as user_id over link_id.
   * @param connect_msecs From the dial's start to its TCP connect.
   */
  void connectionTestDialed( const QUuid& test_id, VNumber user_id, quint64 link_id, qint64 connect_msecs );

  /**
   * @brief A connection test's dial ended without a handshake (and, with the legacy bridge, without an old HELLO either).
   * @param facts What its socket recorded -- classifyDialEnd() reads the outcome from them.
   * @param connect_msecs From the dial's start to its TCP connect; -1 if it never connected.
   */
  void connectionTestDialEnded( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs );

  /**
   * @brief A connection test's native dial reached a listener that sent no Hello: the legacy bridge tries an old HELLO there now.
   * @param facts What the native dial's socket recorded -- connectionTestDialEnded() repeats them if the old HELLO fails too.
   * @param connect_msecs From the dial's start to its TCP connect.
   */
  void connectionTestLegacyRetrying( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs );

  /**
   * @brief A connection test's native dial reached a listener that sent no Hello, and the old HELLO is withheld there: a network password is set.
   *
   * The test's own retry would send a 5.x there the password's hash, as any
   * dial would (withholdsLegacyDialTo()). The test's dial ends here, in
   * place of connectionTestDialEnded().
   * @param facts What the native dial's socket recorded.
   * @param connect_msecs From the dial's start to its TCP connect.
   * @param search_reaches_legacy Whether a person's search sends the old datagram a 5.x dials on: not when the administrator announces only to the listed hosts.
   */
  void connectionTestLegacyWithheld( const QUuid& test_id, const DialEndFacts& facts, qint64 connect_msecs, bool search_reaches_legacy );

  /** @brief A BeeBEEP 5 answered at a connection test's address: the bridge's old HELLO completed, or the bridge already held a link there. */
  void connectionTestLegacyAnswered( const QUuid& test_id );

  /**
   * @brief The link a connection test dialed closed before endConnectionTestLink() -- the peer's Bye, when one came, says why.
   * @param test_id The test.
   * @param received_bye The peer said Bye.
   * @param bye_reason The Bye's code; Unspecified without one.
   */
  void connectionTestLinkEnded( const QUuid& test_id, bool received_bye, LinkByeReason bye_reason );

  /**
   * @brief probeWayBack() finished.
   * @param test_id The test the requester named.
   * @param way_back How the dial back went.
   * @param msecs How long it took to end; -1 when nothing was dialed.
   */
  void wayBackProbed( const QUuid& test_id, ConnectionTestWayBack way_back, qint32 msecs );

  /**
   * @brief Saved rows announceToSavedAddresses() took that no unicast Announce will reach: their dial need not wait for an answer.
   *
   * Said at once for what is known when the rows arrive, and later for a
   * named row whose lookup left nothing to announce to. Meant to be
   * connected to Core::onSavedAddressesNotAnnounced().
   * @param rows The rows, as Core passed them.
   */
  void savedAddressesNotAnnounced( const QList<KnownAddress>& rows );

  /**
   * @brief The saved-addresses run sent its last datagram: every saved row an Announce can reach has had it.
   *
   * **The answers' wait counts from here, not from the request**: the run
   * is paced, and a start's opens after a random delay, so the last saved
   * address may hear us many seconds after Core asked. Said at the end of
   * every such run, a restart's and a search's too; Core listens only while
   * its start's rows wait. Meant to be connected to Core::onSavedAddressesAnnounced().
   */
  void savedAddressesAnnounced();

  /**
   * @brief A search's own-subnet run finished: its last address was sent and `announceOwnSubnetRunAnswerWaitMsecs` passed.
   *
   * **Only a run that really finished**: one cut short (the network
   * stopped or changed, announcing stopped, a new search started a new run)
   * says nothing, so "nobody answered" is never said of a run that did not
   * ask everyone. A run widened by a farther search ends once, with its
   * total. Meant to be connected to Core::onOwnSubnetRunEnded().
   * @param addresses The addresses the run announced to.
   * @param answered Those of the round's runs that answered meanwhile.
   */
  void ownSubnetRunEnded( int addresses, int answered );

  /**
   * @brief How far the search's unicast Announces are: at each change of phase, and once a second until it is over.
   *
   * Every second even with nothing new: a silence says the network is
   * gone. Meant to be connected to Core::onSearchRunProgressed().
   */
  void searchRunProgressed( const SearchRunProgress& run );

  /** @brief One round-trip sample on a link reported by linkUp(): a Pong answered a keepalive Ping, or an RTT probe sent every c_rttProbeIntervalTicks ticks while the peer has more than one link. */
  void linkRttMeasured( VNumber user_id, quint64 link_id, int rtt_msecs );

  /**
   * @brief A link reported by linkUp() has stopped answering: a message the peer owed an answer to, and then a Ping, both went unanswered.
   *
   * **A link, not a peer**: a node may hold more than one link to the
   * same user (c_maxLinksPerPeer), and one of them failing says nothing
   * about the other. Core decides what it means for the user.
   */
  void linkNotResponding( VNumber user_id, quint64 link_id );

  /** @brief A link that had stopped answering has said something. */
  void linkRespondingAgain( VNumber user_id, quint64 link_id );

  /**
   * @brief Our own side of a local interface went into, or out of, "connection problems" (SmartSilenceJudge's "me").
   *
   * While it lasts nobody on that interface is reported as not
   * responding (the reports are held, never dropped), and Core tries no
   * relay path and dials nothing for queued messages. Cleared by the
   * first byte read from anyone on the interface, by the interface going
   * away, and by the network going down.
   */
  void connectionProblemsChanged( const QString& interface_name, bool has_problems );

  /**
   * @brief We are sure user_id stopped answering us and that our side works: its group's other members may be told ("please check X").
   *
   * Emitted once per report, and only when every guard of the safe case
   * held on the network side: our own write, a Peer verdict backed by a
   * read on the interface, a second Ping met by hintConfirmMsecs of
   * silence, the interface up, no "me", no late tick. Core adds the
   * group facts (SmartPeerCheck).
   */
  void peerSuspected( VNumber user_id );

  /**
   * @brief Emitted once start() has actually bound a TCP listener, reporting whichever port won the three-step fallback described in start()'s own doc comment.
   *
   * Meant to be connected (AutoConnection) to Core::onNetworkListeningStarted()
   * in ServiceHost::wireCoreAndNetworkManager() -- the port a caller should
   * persist (ListenPortStore::save()) as next run's preferred one lives
   * here, not in start()'s own return value, since start() only ever
   * reports overall success/failure, never which of the three candidate
   * ports actually bound.
   * @param listen_port The TCP port start() actually bound.
   */
  void listeningStarted( quint16 listen_port );

  /**
   * @brief Whether another program holds the UDP discovery port: true when start() or a rebind could not bind it, false when a later retry did.
   * @param busy True while the discovery port is held by someone else.
   * @param port The discovery port.
   */
  void discoveryPortBusyChanged( bool busy, quint16 port );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief identityResolutionRequested()'s counterpart for a legacy peer; answer with resolveLegacyIdentity(). */
  void legacyIdentityResolutionRequested( const QUuid& peer_uuid, LegacyConnection* connection, const NetworkAddress& peer_address );

  /** @brief A legacy peer became ready as user_id at network_address, right before peerConnected() for it (which carries no address); sends_receipts false for a 5.x that never acknowledges a message; meant for Core::onLegacyPeerConnected(). */
  void legacyPeerConnected( VNumber user_id, const NetworkAddress& network_address, bool sends_receipts );
  /** @brief The bridge's link to user_id went down, alongside the peerDisconnected() every link's end emits: meant for Core::onLegacyPeerDisconnected(). */
  void legacyPeerDisconnected( VNumber user_id );

  /** @brief LegacyManager::savedOldGenerationPeersLoaded(), forwarded from start(); meant for Core::onLegacyKnownPeersLoaded(). */
  void legacyKnownPeersLoaded( const QList<QUuid>& user_uuids );

  /** @brief LegacyManager::sharedAccountsKnown(), forwarded; meant for Core::onLegacySharedAccountsKnown(). */
  void legacySharedAccountsKnown( const QList<QUuid>& account_uuids );

  /** @brief LegacyManager::savedUsersLeftToNobody(), forwarded from start(); meant for Core::onLegacyUsersLeftToNobody(). */
  void legacyUsersLeftToNobody( const QList<QUuid>& user_uuids );

  /** @brief LegacyManager::upgradedInstallationMet(), forwarded; meant for Core::onLegacyUpgradedInstallationMet(). */
  void legacyUpgradedInstallationMet( const QUuid& native_uuid, const QUuid& legacy_uuid );

  /** @brief LegacyManager::savedAddressesLoaded(), forwarded from start(); meant for Core::onLegacyKnownAddressesLoaded(). */
  void legacyKnownAddressesLoaded( const QList<KnownAddress>& addresses );

  /** @brief The legacy file transfer engine's reports, forwarded; meant for Core's onLegacyFileTransfer*() slots. */
  void legacyFileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state );
  void legacyFileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, qint64 bytes_transferred );
  void legacyFileTransferCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QString& local_path );
  /** @brief LegacyManager::fileReceivedInMemory(), forwarded: a 5.x's voice note, whole; answered by settleLegacyFileReceivedInMemory(). */
  void legacyFileReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );
  /** @brief LegacyManager::fileUploadBytesRequested(), forwarded: answered by grantLegacyFileUploadBytes(). */
  void legacyFileUploadBytesRequested( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, bool convert_to_wav );
#endif

private:

private slots:
  /** PresenceAnnouncer::otherPasswordHeard(). */
  void onOtherPasswordDatagram( const QHostAddress& sender_address );
  /** @brief A discovery datagram arrived on any discovery socket: handed to PresenceAnnouncer, unless `AcceptOnlyFromListed` drops it unread (setListedHostsPolicy()). */
  void onDiscoveryDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                                    int interface_index, const QHostAddress& destination_address );
  /** @brief Writes one of PresenceAnnouncer's datagrams to every active discovery transport; under `AnnounceOnlyToListed`, to none. */
  void onDiscoveryDatagramReady( const QHash<int, QByteArray>& per_interface );
  /** @brief Every "new here" Announce also goes to each `udp` host to contact (m_announceTargets); with the legacy bridge, the old `BEE-BEEP` datagram goes out next to it. */
  void onNewHereAnnounced();
  /** @brief Fills in the class of the interface an accepted Announce arrived on, and passes it on as announceHeard(). */
  void onAnnounceAccepted( HeardAnnounce heard );
  /** @brief What a local interface is, for a link (describeLink()) and for the interface an Announce arrived on: Ethernet, WiFi, Loopback, or Other for anything else or an invalid one. */
  [[nodiscard]] static PeerLink::Class interfaceClass( const QNetworkInterface& network_interface );
  /** @brief Writes a unicast Announce (a newcomer's answer, a run's, a host line's) to its one address, on the transport of its family; never to an address ListedHostsPolicy refuses. */
  void onDiscoveryUnicastReady( const QByteArray& datagram, const QHostAddress& address, quint16 port );
  void onIncomingSocketDescriptor( qintptr socket_descriptor );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  void onInboundClassified( qintptr socket_descriptor, bool is_legacy );
  void onLegacyPeerFound( const NetworkAddress& network_address );
  void onLegacyPeerAddressConfirmed( VNumber user_id, const NetworkAddress& network_address, bool sends_receipts );
  void onLegacyOutboundHandshakeRefused( const NetworkAddress& network_address );

  /**
   * @brief A legacy dial reached a 5.x under another network password (LegacyManager::outboundRefusedForPassword()).
   *
   * The address stays a 5.x one (m_legacyAddresses, its saved row), never
   * tried natively. **Never dialed again this run**: each old dial hands
   * our password's token to a host that has just shown another password,
   * and a 5.x only heard is never dialed (onLegacyPeerFound()). It dials
   * in, put right, and is never held.
   */
  void onLegacyOutboundRefusedForPassword( const NetworkAddress& network_address );

  /**
   * @brief A 5.x dialed in under another network password and was refused: counted, and its host logged once a run.
   *
   * **Deliberately once per host**: a 5.x dials whoever it hears, and our
   * old datagram goes every `legacyBeepPeriodSecs` where a 5.x is a fact,
   * so one under another password dials in every period, from a new port
   * each time.
   */
  void onLegacyInboundRefusedForPassword( const NetworkAddress& network_address );

  /** @brief Logs why a legacy dial to network_address does not leave, once per address and cause until a 5.x link there completes. */
  void logLegacyDialSkippedOnce( const NetworkAddress& network_address, const char* cause );

  /**
   * @brief onLegacyOutboundHandshakeRefused()'s mirror: a native dial not from discovery reached network_address but got no handshake and no Bye, so it is dialed once with the old protocol.
   *
   * That silence is exactly what an old BeeBEEP 5.x client does with a
   * native first frame (it misreads the length prefix and waits forever),
   * so the native side gives up on its own handshake timeout first. Never
   * for an address already tried the other way this run
   * (m_otherProtocolTriedAddresses), so the two retries cannot bounce a
   * third-party listener between them.
   */
  void retryAsLegacyOnce( const NetworkAddress& network_address );

  /**
   * @brief Whether a 5.x dial to network_address is withheld: a network password is set and the address is not a 5.x one already saved, imported or confirmed (m_legacyAddresses).
   *
   * **The dialer speaks first in 5.x**, and its HELLO carries
   * SHA1( nickname + hex( SHA1( password ) ) ) under the all-zero key every
   * 5.x uses: dialing an address learned from one unauthenticated 5.x
   * datagram or Bonjour record, or retrying a silent native dial with the
   * old protocol, hands the network password to whoever sent it, at two
   * SHA-1 per guess. So with a password set this side lets the 5.x dial in
   * (as a listener it checks the caller's token first), and dials only the
   * 5.x addresses the person or a completed handshake gave it. Without a
   * password there is nothing to hand out: nothing changes. Counted
   * (legacyDialsWithheld).
   */
  [[nodiscard]] bool withholdsLegacyDialTo( const NetworkAddress& network_address, const char* road );
#endif
  /**
   * @brief An Announce worth a dial (PresenceAnnouncer::peerAnnounced()): notes whether it was sent to one of our own addresses, then dials as onPeerFound().
   *
   * **The fact, not the decision**: an Announce addressed to us is marked on
   * the dial's Connection (setDialedForUnicastAnnounce()); whether that makes
   * the address worth saving is Core's to say.
   * @param network_address The peer's address and TCP port.
   * @param destination_address The address the Announce was sent to; null when the OS did not say, taken as not ours.
   */
  void onPeerAnnounced( const NetworkAddress& network_address, const QHostAddress& destination_address, const QUuid& peer_uuid );
  void onPeerFound( const NetworkAddress& network_address );
  void onConnectionIdentityAnnounced( const QUuid& peer_uuid, const QByteArray& peer_static_key );
  void onConnectionClosed();

  /**
   * @brief The peer proposed retiring the link that emitted Connection::linkRetireReceived().
   *
   * Ignored unless the link negotiated multi-link and link_id names it.
   * Otherwise the link stops being chosen for new sends and LinkRetireAck
   * goes back on it -- at once if another link to the peer is usable here,
   * or from resolveIdentity() once one is (answerPendingLinkRetires()),
   * since until then this link is still the only one carrying traffic.
   */
  void onLinkRetireReceived( quint64 link_id );

  /** @brief The peer drained a link this side proposed to retire: finishRetiringLink() closes it. Ignored for a link not waiting for one. */
  void onLinkRetireAckReceived( quint64 link_id );

  /** @brief Forwards a ConnectionSocket::rttMeasured() sample as linkRttMeasured() for an announced link. */
  void onConnectionRttMeasured( int rtt_msecs );

  /** @brief Forwards ConnectionSocket::peerNotResponding() as linkNotResponding() for an announced link. */
  void onConnectionNotResponding();

  /** @brief Forwards ConnectionSocket::peerRespondingAgain() as linkRespondingAgain() for an announced link. */
  void onConnectionRespondingAgain();

  /** @brief The probe on send pinged a link: SmartSilenceJudge says whether a read already explains the silence, or whom to ask. */
  void onConnectionProbePingSent();

  /** @brief A link with a question in flight read something: its judgment, if any, is over (forgetJudgment()). */
  void onConnectionProbeAnswered();

private:
  /** @brief Which link limit refuses a resolved link -- see resolveIdentity(). */
  enum class LinkLimit
  {
    None,            /**< Taken. */
    OtherKeyCeiling, /**< Past `maxOtherKeyLinksPerUser` links of its user not proving the pinned key. */
    Total            /**< Past maxIdentifiedLinks(). */
  };

  /**
   * @brief Which link limit refuses a resolved link, if any -- see resolveIdentity().
   * @param connection The link being resolved, not yet ready.
   * @param user_id Its resolved user.
   * @param proves_pinned_key As resolveIdentity() took it.
   * @param always_admitted As resolveIdentity() took it.
   */
  [[nodiscard]] LinkLimit linkLimitRefusal( const Connection* connection, VNumber user_id, bool proves_pinned_key, bool always_admitted ) const;

  /**
   * @brief Proposes retiring the links RedundantLinkSelector picks among links -- all of them ready and to the same peer: every link on an already-used path but the lowest id, then the worst beyond c_maxLinksPerPeer.
   *
   * **Only the side with the smaller private uuid proposes**, so the two
   * ends never retire different links; the other side just answers. A link
   * already being retired is neither proposed again nor counted.
   * Each loser gets LinkRetire on itself and stops being chosen for new
   * sends; LinkRetireAck, or c_linkRetireAckTimeoutTicks ticks without one,
   * leads to finishRetiringLink(). Nothing is closed before the peer
   * confirms it stopped sending on the link, so no frame in flight is lost:
   * a Bye straight away would drop whatever the peer sent before reading it.
   */
  void proposeRetiringRedundantLinks( const QList<Connection*>& links );

  /** @brief Sends the LinkRetireAck still owed on each of user_id's links the peer proposed to retire, now that another link to it is usable. */
  void answerPendingLinkRetires( VNumber user_id );

  /** @brief Sends LinkRetireAck on connection, naming its own link id. */
  void sendLinkRetireAck( Connection* connection );

  /**
   * @brief Ends the retirement this side proposed for connection: Bye and closing, or keeping it.
   *
   * **Kept when nothing else is left**: if the link meant to stay went away
   * meanwhile, this link is un-marked and stays in use instead of leaving
   * the peer unreachable.
   * @param ack_timed_out True when called for the timeout rather than a LinkRetireAck, only for the log.
   */
  void finishRetiringLink( Connection* connection, bool ack_timed_out );

  /** @brief Sends an RTT probe (ConnectionSocket::probeRtt()) on every usable link of each peer that has more than one. */
  void probeRttOnPeersWithSeveralLinks();

  /** @brief A link to user_id other than excluded that sendMessage() may choose first -- see isUsable(). */
  [[nodiscard]] Connection* usableConnectionTo( VNumber user_id, const Connection* excluded ) const;
  /**
   * @brief A usable link other than connection, to its user, proving the same static key: what retiring connection leaves of that installation.
   *
   * **Deliberately not usableConnectionTo()**: a link of another key under
   * the same uuid -- another installation, or an impostor -- is no link to
   * this one, so a retire never leaves only such a link behind.
   */
  [[nodiscard]] Connection* usableLinkOfSameKey( const Connection* connection ) const;

  /** @brief True for a link sendMessage() may choose first: ready, not closing, not being retired, no Bye received. */
  [[nodiscard]] bool isUsable( const Connection* connection ) const;

  /**
   * @brief Tears down a connection that closed (or that closeLink() closes) and reports what that means: linkDown() for an announced link, peerDisconnected() for a peer's last one.
   *
   * The body of onConnectionClosed(), shared with closeLink().
   */
  void handleConnectionGone( Connection* connection );

  /**
   * @brief Remembers the address of a link being retired, for the peer at its other end -- see isRetiredLinkAddressOfOnlinePeer().
   *
   * **Why**: discovery hits are deduplicated only against live connections
   * (hasConnectionTo()). Once a redundant link is gone, the next broadcast,
   * multicast or Bonjour hit at its address -- typically the peer's
   * non-preferred family -- would dial it again, only for the handshake to
   * end in the same retirement.
   */
  void rememberRetiredLinkAddress( const Connection* connection );

  /**
   * @brief True if network_address belongs to a link retired while its peer is still connected through another one: a discovery hit there is not dialed.
   *
   * An entry whose peer has no announced link left is dropped here, and the
   * address may be dialed again.
   */
  [[nodiscard]] bool isRetiredLinkAddressOfOnlinePeer( const NetworkAddress& network_address );

  /**
   * @brief Describes a ready connection as a PeerLink: its link id, the local interface owning its local address and that interface's class, and both addresses folded by NetworkAddress::normalizedHostAddress().
   *
   * A loopback local address is PeerLink::Class::Loopback whatever
   * interface owns it; an address no interface owns gets an empty
   * interface name and Class::Other.
   */
  [[nodiscard]] static PeerLink describeLink( const Connection* connection );

  /** @brief True while some ready connection to user_id is not a losing duplicate -- the peer stays announced, see onConnectionClosed(). */
  [[nodiscard]] bool hasAnnouncedConnectionTo( VNumber user_id ) const;

  /**
   * @brief True for a ready connection that announces its peer: not a losing duplicate, nor a link retired with its Bye.
   *
   * **Deliberately a link closePeerLinks() is closing still counts**:
   * nothing more leaves on it, but its peer is still there until it
   * ends, and its end is the peer's peerDisconnected() when it is the
   * last -- never the silent end of a losing duplicate.
   */
  [[nodiscard]] bool announcesItsPeer( const Connection* connection ) const;

  /** @brief Drops connection from every per-link bookkeeping set, once it leaves m_connections. */
  void forgetConnectionState( Connection* connection );

  /** @brief SmartSilenceJudge's key for connection: our own pointer, never the link id a remote dialer chose. */
  [[nodiscard]] static quint64 judgeKeyOf( const Connection* connection ) noexcept;

  /** @brief The live connection judgeKeyOf() gave key, or nullptr once it is gone. */
  [[nodiscard]] Connection* connectionForJudgeKey( quint64 key ) const;

  /** @brief The facts SmartSilenceJudge needs about every usable announced link on interface_name, read at one instant. */
  [[nodiscard]] QList<SmartSilenceJudge::LinkFacts> linkFactsOn( const QString& interface_name ) const;

  /** @brief Sends each witness its Ping (ConnectionSocket::probeRtt(): never gated by the Ping retry). */
  void pingWitnesses( const QList<quint64>& keys );

  /** @brief One tick of the judge: a late tick forgives, open rounds advance, "me" clears -- run before the sockets tick. */
  void advanceSilenceJudge( qint64 tick_gap_msecs );

  /** @brief Acts on a verdict for connection, whichever call gave it. */
  void applySilenceVerdict( Connection* connection, SmartSilenceJudge::Verdict verdict, bool is_by_evidence );

  /**
   * @brief Lets go of the reports held on interface_name once it is neither "me" nor under an open judgment.
   * @param report True: a silence "me" was ruled out for is reported now; false: every held link is asked again (restartProbe()).
   */
  void releaseHeldReports( const QString& interface_name, bool report );

  /**
   * @brief connection's judgment is dropped with no verdict (it answered, or it is closing) -- and the reports held on its interface for it are let go.
   *
   * **Never left waiting**: a report held because *another* judgment on
   * the interface was open would otherwise wait for a verdict that never
   * comes, and reach Core only when its link died.
   */
  void forgetJudgment( Connection* connection );

  /**
   * @brief The one place linkNotResponding() is emitted: and when the judge says the verdict was read-backed on our own write, the second Ping goes out.
   */
  void reportNotResponding( Connection* connection );

  /** @brief The links whose second Ping met hintConfirmMsecs of silence -- each, if still fit, says peerSuspected(). */
  void emitConfirmedSuspects( const QList<quint64>& keys );

  /** @brief The interface name a described link leaves from; empty when none owns it. */
  [[nodiscard]] QString interfaceOf( Connection* connection ) const;

  /** @brief Everything the judge knows goes, and each interface that was in "me" is announced out of it -- the network was stopped or went down. */
  void resetSilenceJudge();

  /**
   * @brief The facts attemptConnectionTo() and the dequeue both check: not blocked, not already connected, not a retired link's address.
   *
   * **Asked twice for every queued dial**: at the request and again when
   * the entry leaves SmartDialer's queue, since the peer usually
   * connects by itself while its dial waits.
   */
  [[nodiscard]] bool isWorthDialing( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid );

  /**
   * @brief The re-check of a queued dial when its turn comes: isWorthDialing(), except that an address held only by a connection not yet handshaked (native, or the legacy bridge's) postpones instead of dropping.
   *
   * See SmartDialer::takeDue() for why.
   */
  [[nodiscard]] SmartDialer::Recheck recheckBeforeDial( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid );

  /** @brief Starts one dial SmartDialer let through: the single place an outbound native Connection is created. */
  void startDial( const SmartDialer::Dial& dial );

  /** @brief Starts every queued dial whose turn has come, then re-arms the dial timer. */
  void dispatchDueDials();

  /** @brief Arms m_dialTimer for SmartDialer's next due entry (or stops it), and publishes the dialer's gauges. */
  void armDialTimer();

  /**
   * @brief Ends one dial's life as a dial: its in-flight slot, its counters. A no-op for a connection that is not a dial in flight.
   *
   * **The one path an in-flight slot is released on**, whatever the end:
   * handshake (onConnectionHandshakeCompleted()), any close
   * (forgetConnectionState(), reached from removeConnection() and
   * disconnectPeer()), or a teardown (forgetAllConnectionStats(), from
   * stop() and disconnectAllPeers()). A leaked slot is a dialer that stops
   * dialing after a week.
   */
  void settleDial( Connection* connection, std::optional<DialOutcome> outcome );

  /** @brief Publishes SmartDialer's gauges to NetworkStats -- right where a dial starts or ends, so they never lag dialsInProgress by more than one store. */
  void publishDialerState();

  /** @brief A dial that never connected reported a socket error (refused, unreachable): it has ended, so the connection goes now rather than at the connection timeout. */
  void onConnectionError();

  /** @brief Tells SmartDialer how many peers are announced right now, for the discovery answer's jitter -- after every peerConnected()/peerDisconnected(). */
  void noteOnlinePeersToDialer();

  /** @brief One of this manager's connections completed its handshake: counts it, and settles its dial if it was one. */
  void onConnectionHandshakeCompleted();

  /**
   * @brief Settles every connection still counted in NetworkStats, for a teardown that deletes them all at once.
   *
   * stop() destroys m_connections wholesale rather than one
   * removeConnection() at a time, so nothing would ever bring the two
   * gauges (established connections, dials in progress) back down --
   * after a network restart they would report connections that no longer
   * exist. A counter that survives a restart is worse than no counter.
   */
  void forgetAllConnectionStats();

  Connection* createConnection();
  /** True for an address on a network we joined (or loopback, or IPv6 link-local), and for any while no network is known yet: what a discovery dial may reach. */
  [[nodiscard]] bool isOnJoinedNetwork( const QHostAddress& address ) const;
  /** True for an address on one of our joined subnets that is not this machine's: never while no network is known, never loopback. What inboundLinkUp() asks of a peer. */
  [[nodiscard]] bool isOtherHostOnJoinedNetwork( const QHostAddress& address ) const;
  /** A discovery dial toward an identity not linked here, not answering a unicast Announce of ours: true when the newcomer budget has room, and it takes one. */
  [[nodiscard]] bool isNewcomerDialAllowed( const NetworkAddress& network_address, const QUuid& peer_uuid );
  /** The config a connection made now takes: the store's snapshot when one is set, else the manager's own -- see setConnectionConfigStore(). */
  [[nodiscard]] Connection::Config liveConnectionConfig() const;
  /** The numbers SmartHelloRefusals counts by, from @p config. */
  [[nodiscard]] static SmartHelloRefusals::Params helloRefusalParams( const Connection::Config& config ) noexcept;
  /** An accepted connection's Hello did not open: counted per host, one warning per window, and the refusal held for a host that insists. */
  void onConnectionHelloNotOpened( Connection* connection );
  /** The numbers SmartOtherPasswordHosts counts by, from @p config. */
  [[nodiscard]] static SmartOtherPasswordHosts::Params otherPasswordParams( const Connection::Config& config ) noexcept;
  /** A datagram or a Hello of a BeeBEEP under another network password from host: counted on every network (SmartOtherPasswordHosts). */
  void noteOtherPassword( const QHostAddress& host );
  /** Tells Core the hosts now, when they changed. */
  void publishOtherPasswordHosts();
  /** A discovery datagram the listen-only key opened (PresenceAnnouncer::ownPasswordHeard()). */
  void onOwnPasswordDatagram( const QHostAddress& sender_address );
  /** Emits ownPasswordHostsChanged() with the confirmed hosts. */
  void publishOwnPasswordHosts();
  /** The numbers SmartLocalNetworkReach decides by, from @p config. */
  [[nodiscard]] static SmartLocalNetworkReach::Params localNetworkReachParams( const Connection::Config& config ) noexcept;
  /** Logs a change of the broadcasts' reach with the system's error text, then publishLocalNetworkState(). */
  void publishLocalNetworkReach();
  /** Tells Core whether the local network is refused, by either road, once per change. */
  void publishLocalNetworkState();
  void acceptNativeDescriptor( qintptr socket_descriptor );
  /**
   * @brief What the per-host handshake cap counts for host: native connections not ready for use (except one), the
   *        sniffer's waiting descriptors, and the bridge's 5.x connections and file-port requests not ready.
   */
  [[nodiscard]] qsizetype handshakingFrom( const QHostAddress& host, const Connection* except = nullptr ) const;
  /** @brief What inboundNotReadyMax counts: accepted connections not ready for use (except one), at every door together. */
  [[nodiscard]] qsizetype inboundNotReady( const Connection* except = nullptr ) const;
  /** @brief The 5.x file port's door: why a connection from host is refused (blocked, not listed, a cap), empty to admit it. */
  [[nodiscard]] QString legacyFilePortRefusal( const QHostAddress& host, quint16 port ) const;
  void setupConnection( Connection* connection );
  /**
   * @brief Lets a connection go once this manager has forgotten it: aborted and deleted, or lingering until its Bye is read (ConnectionSocket::closeConnection()).
   *
   * **Bounded**: `closeLingerMaxPerHost` toward one host and `closeLingerMax`
   * in all; past either the socket closes at once. A lingering socket reads
   * nothing it keeps, so one costs a timer, not memory.
   */
  void releaseConnection( Connection* connection );
  void removeConnection( Connection* connection );
  /**
   * @brief True if a live or connecting connection (native, or legacy through the bridge) already targets network_address.
   *
   * NetworkAddress folds IPv4-mapped addresses: a peer found as
   * "::ffff:192.168.2.10" and dialed as "192.168.2.10" is one target, not
   * two dials racing each other into a duplicate.
   */
  [[nodiscard]] bool hasConnectionTo( const NetworkAddress& network_address, const QUuid& peer_uuid = QUuid() ) const;

  /**
   * @brief Shared dedup-then-dial logic behind both onPeerFound() and connectToAddress().
   * @param reason What kind of dial this is. DialReason::Discovery -- from onPeerFound() alone -- is what the new Connection's setViaDiscovery() records; see Connection::viaDiscovery()'s own doc comment.
   */
  void attemptConnectionTo( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief Looks host_name up and hands its addresses to on_found, on this thread; an empty list when the lookup failed.
   *
   * **An answer after a stop() is dropped** (m_hostLookupRound), so a slow
   * resolver never dials or announces into a network we have left.
   */
  void lookUpHost( const QString& host_name, std::function<void( const QList<QHostAddress>& )> on_found );

  /** @brief This machine's addresses when reaching one of them on port would reach this installation (port is ours for its kind); empty otherwise. */
  [[nodiscard]] QList<QHostAddress> ownAddressesOn( quint16 port, quint16 own_port ) const;

  /** @brief Contacts every setHostsToContact() host once: dials the `tcp` ones, looks the `udp` ones up into m_announceTargets. */
  void contactHosts();

  /** @brief The hosts files' lines, then the added addresses not among them; without the added networks where they may not be asked. */
  [[nodiscard]] QList<HostToContact> hostsToContact() const;

  /** @brief Dials the `tcp` hosts to contact: at a start or a change of network, and at every search. */
  void dialHostsToContact();

  /** @brief Takes the hosts to contact again for answersAnnounceFrom(), keeping the names' lookups. */
  void refreshContactedHosts();

  /** @brief Says once how many unicast Announces of the round were lost: one line a round, never one an address. */
  void reportRoundUnicastsLost();

  /** @brief Writes one unicast discovery datagram through its family's socket, behind the administrator's list. @return True when the socket lost it. */
  bool writeDiscoveryUnicast( const QByteArray& datagram, const QHostAddress& address, quint16 port );

  /**
   * @brief Tells m_listenPort to everyone who keeps it past a start: Core, the announcer, the multicast group, the 5.x bridge.
   *
   * **One place for both roads**, start() and reopenListeners(): whoever
   * goes on saying the old port after a return sends every peer to the
   * program that took it. The transports reopened with the listener (the
   * broadcaster, IPv6, Bonjour) are given it as they start.
   */
  void tellListenPort();

  /** @brief Binds m_server to listen_port, else to defaultListenPort(), else to any port (start()'s three steps); false, logged, when none binds. */
  [[nodiscard]] bool listenWithFallbacks( quint16 listen_port );

  /**
   * @brief Sends our last Announce once to a host connectToHost() dials, on the default discovery port: the other side dials back if our dial cannot reach it.
   *
   * **In parallel with the dial, not after it fails**: a dial that cannot
   * get through (a listening port other than the default, a path that
   * lets only the discovery port through) would only be known to fail
   * after its connect timeout and its retries, while the datagram costs
   * nothing; whichever arrives first makes the connection, and the two
   * crossing dials converge to one link. Skipped with discovery off, and
   * for an address of this machine (our own discovery port is ourselves).
   */
  void announceTo( const QList<QHostAddress>& addresses, const QString& host );

  /** @brief Adds one resolved `udp` host to m_announceTargets and sends it the last Announce at once, the burst having already begun. */
  void addAnnounceTarget( const QList<QHostAddress>& addresses, quint16 port, const QString& host );

  /**
   * @brief The saved rows no unicast Announce can reach: discovery off, no discovery socket of the row's family, this machine, a blocked host, or past the run's cap.
   *
   * **A named row counts as announced** while any discovery socket is
   * open: its family is known only after the lookup, and a lookup that
   * yields nothing to announce to reports the row then.
   * @param rows The rows Core passed.
   * @return The rows whose dial need not wait for an answer.
   */
  [[nodiscard]] QList<KnownAddress> savedRowsNotAnnounced( const QList<KnownAddress>& rows ) const;

  /** @brief Starts the saved-addresses run of the round in progress, unless one is still going: literal rows at once, named ones as they are looked up. */
  void startSavedAddressesRun();

  /** @brief Starts the subnet-lines run of the hosts file (SmartUnicastAnnounce::subnetLineTargets()) with every "new here" Announce, unless one is still going. Datagrams only, never a dial. */
  void startSubnetLinesRun();

  /**
   * @brief Starts the own-subnet run a search asked for (SmartUnicastAnnounce::ownSubnetTargets()), at the distance it asked. Datagrams only.
   *
   * As many /24s as SmartUnicastAnnounce::searchBlocks() says; at Medium
   * and Far across our prefix unless the administrator forbids it
   * (ListedHostsPolicy::searchesBeyondOwnNetwork()). **A run still going
   * is extended, never restarted**: a farther search adds the addresses
   * beyond the running one's, a nearer or equal one adds nothing.
   */
  void startOwnSubnetRun();
  /** @brief The own-subnet run ends with no word: the network stopped or changed, announcing stopped, or a new run starts. */
  void cutOwnSubnetRunShort();

  /** @brief Nobody else of a search's runs is asked: our own subnet's and the subnet lines'. */
  void dropSearchRuns();

  /** @brief Says where the search is now (searchRunProgressed()) and keeps phase; after an over one, nothing more. */
  void reportSearch( SearchRunProgress::Phase phase );

  /** @brief No search is reported any more. */
  void endSearchReports();

  /** @brief Moves the reported search to the phase its runs are in: asking while one has addresses left, then their answers. */
  void followSearch();

  /**
   * @brief Sends a round's unicast Announce to one target, one that says "new here" however late in the round (PresenceAnnouncer::roundAnnounceDatagram()), and, on a person's search where BeeBEEP 5.x is a fact here (legacyRidesRoundUnicast()), the old `BEE-BEEP` datagram to the same address and port.
   *
   * The one place for a search's or a start's unicast: the runs
   * (dispatchUnicastAnnounces()), the `udp` hosts to contact and the hosts
   * resolved by name, each already claimed once per round. A 5.8.6 reads
   * only `BEE-BEEP`, so without it a target off the broadcast's reach is
   * never found. A run's target then costs two of its pace's tokens
   * (legacyRidesRoundUnicast()). **Deliberately not the newcomer's answer**, which stays
   * native only (onDiscoveryUnicastReady() straight from the announcer):
   * an old peer dials on its own broadcast, and is never a newcomer here.
   * @param is_dialed_anyway Core dials this address if its peer does not link, as it does a start's saved addresses: our
   * last Announce is enough, the answer a "new here" one asks for would be a datagram for nothing.
   */
  void announceRoundUnicast( const QHostAddress& address, quint16 port, bool with_old_datagram, bool is_dialed_anyway = false );

  /** @brief True when the old `BEE-BEEP` rides beside each round's unicast Announce: the bridge on, LegacyManager::isOldGenerationHere(), and the round opened by a person's search (m_roundAsked), never a start's; also what each run's target costs (SmartUnicastAnnounce::setDatagramsPerTarget()). */
  [[nodiscard]] bool legacyRidesRoundUnicast() const;

  /**
   * @brief The one place the old `BEE-BEEP` goes out from a round or a period: by broadcast (and multicast), and where a 5.x is a fact to each host to contact.
   * @param repeated True for the period's (SmartLegacyBeep), which goes only where a 5.x is a fact; false for a round's, whose broadcast goes as always.
   *
   * A 5.x broadcasts only when it starts, and dials only whom it hears: one
   * that starts after us under our network password (never dialed by us,
   * withholdsLegacyDialTo()) links only if our datagram comes again. Nothing
   * while dark, stopped, or with discovery off; the broadcast never under
   * AnnounceOnlyToListed, the unicast only to a host that policy allows.
   */
  void sendLegacyBeep( bool repeated );

  /** @brief The old datagram by unicast to target, where a 5.x is a fact: IPv4 only (a 5.x listens on IPv4), behind the administrator's list. */
  void sendLegacyBeepTo( const NetworkAddress& target );

  /** @brief Writes one `BEE-BEEP` to address:port and counts it. */
  void writeLegacyBeepUnicast( const QHostAddress& address, quint16 port );

  /** @brief True when a subnet line's run carries the old `BEE-BEEP` at any round, a start's included: the bridge on and LegacyManager::isOldGenerationHere() (never a datagram only heard). */
  [[nodiscard]] bool legacySweepsSubnetLines() const;

  /** @brief What each unicast run's target costs the pace: 2 while the old datagram rides it (legacyRidesRoundUnicast(), or a subnet line's run going under legacySweepsSubnetLines()), else 1. */
  [[nodiscard]] int unicastDatagramsPerTarget() const;

  /** @brief A subnet line's directed broadcast: the last address of its IPv4 subnet (`a.b.c.255` for a /24). */
  [[nodiscard]] static QHostAddress subnetLineBroadcast( const HostToContact& subnet_line );

  /** @brief True where a 5.x is a fact for the old datagram's repeats: LegacyManager::isOldGenerationHere(), or a 5.x datagram heard this run (SmartLegacyBeep). */
  [[nodiscard]] bool isOldGenerationHereForTheBeep() const;

  /** @brief Makes the discovery socket's membership of the 5.x group what listensForLegacyGroup() says, on every joined interface; a failed join said once per network. */
  void applyLegacyGroupListening();

  /** @brief Sends our last Announce to every target m_unicastAnnounce says is due, then re-arms m_unicastAnnounceTimer. */
  void dispatchUnicastAnnounces();

  /** @brief Arms m_unicastAnnounceTimer for m_unicastAnnounce's next due target, or stops it. */
  void armUnicastAnnounceTimer();

  /** @brief True while an IPv6 discovery socket is bound: the IPv6 announce of a start preferring IPv6, or a multicast search's. */
  [[nodiscard]] bool isIPv6DiscoverySocketOpen() const noexcept;

  /** @brief True when a unicast Announce can leave for address: discovery on, a discovery socket of its family bound, not this machine on our discovery port, not refused (isAnnounceRefused()). */
  [[nodiscard]] bool canAnnounceUnicastTo( const QHostAddress& address ) const;

  /** @brief True for a target no unicast Announce goes to: one canAnnounceUnicastTo() refuses, or a host already linked. */
  [[nodiscard]] bool isUnicastAnnounceSkipped( const QHostAddress& address ) const;

  /**
   * @brief Reports whether candidate_address matches an entry blockAddress() recorded.
   *
   * A blocked entry with hostPort() == 0 matches candidate_address's host
   * alone (any port); one with a real port matches host and port both. The
   * host comparison itself always uses QHostAddress::isEqual() with
   * TolerantConversion, not plain operator==/QSet containment: a dual-stack
   * listener (QHostAddress::Any) commonly reports an accepted IPv4 peer's
   * address in its IPv4-mapped IPv6 form (e.g. "::ffff:127.0.0.1"), which
   * does not compare equal to the plain "127.0.0.1" a caller of
   * blockAddress() would naturally pass -- found empirically while testing
   * this feature, not assumed. Note the port half only ever narrows the
   * *outbound* dial case precisely: attemptConnectionTo()'s candidate_address
   * is always a peer's real announced listen port (from a broadcast/gossip
   * hit), but onIncomingSocketDescriptor()'s is the peer's unpredictable
   * ephemeral outbound source port -- port-narrowed blocking on the inbound
   * side only ever matches by coincidence; block the whole host (port 0)
   * there if the goal is to actually refuse a specific peer's inbound
   * connections too.
   */
  [[nodiscard]] bool isAddressBlocked( const NetworkAddress& candidate_address ) const;

  /** @brief True when no link with network_address is made or accepted: blocked (isAddressBlocked()), or off the administrator's list under `AcceptOnlyFromListed`. */
  [[nodiscard]] bool isAddressRefused( const NetworkAddress& network_address ) const;

  /** @brief True when no unicast Announce goes to address: a blocked host (whatever port the block names: our Announce would invite its dial), or one ListedHostsPolicy::allowsAnnounceTo() refuses. */
  [[nodiscard]] bool isAnnounceRefused( const QHostAddress& address ) const;

  SecurityManager& m_securityManager;
  const LinkStaticKeyInterface& m_staticKey;
  QUuid m_localPrivateUuid;
  Connection::Config m_connectionConfig;

  /**
   * Where every new Connection's keepalive numbers come from when one is
   * set, instead of m_connectionConfig's own.
   * **A store and not a value**: these are written from Core's thread
   * (the console's set_parameter, `--param`, beebeep.rc) and read here,
   * on the network thread, whenever a socket is built --
   * ConnectionSocketConfigStore::snapshot() hands out a copy under its
   * mutex, which is precisely why that class exists. A socket keeps the
   * snapshot it was born with, so a number changed at run time reaches
   * the connections made after it.
   */
  ConnectionSocketConfigStore* mp_connectionConfigStore{ nullptr };

  /**
   * The keys of the network password, derived at the top of start() and
   * wiped by stop(); invalid with no password. m_helloSeal is built from
   * them and copied into every new Connection's config.
   */
  NetworkPasswordKeys m_passwordKeys;
  NetworkPasswordKeys m_listenOnlyKeys; /**< From Config::listenOnlyMasterKey: only the datagram key is used, to listen. */
  NetworkPasswordKeys::MasterKeyDeriver m_masterKeyDeriver{ &NetworkPasswordKeys::deriveMasterKey }; /**< See setMasterKeyDeriverForTesting(). */
  HelloSeal m_helloSeal;

  NetworkServer m_server;
  NetworkBroadcaster m_broadcaster;
  NetworkMulticaster m_multicaster;
  NetworkMulticaster m_ipv6Announcer; /**< The IPv6-only multicast announce start() runs while IPv6 is preferred; separate from m_multicaster, so ending a multicast search leaves it running. */
  BonjourBackend m_bonjourBackend;
  BonjourDiscoverer m_bonjour; /**< Declared after m_bonjourBackend, which it uses. */
  bool m_isBonjourEnabled{ false }; /**< Last setBonjourEnabled() value. */
  bool m_isDark{ false }; /**< See isDark(). */
  bool m_preferIPv6{ NetworkDefaults::c_preferIPv6ByDefault }; /**< Last setPreferIPv6() value. */
  /** The monotonic clock PresenceAnnouncer reads, started with this manager. */
  QElapsedTimer m_announceClock;
  /** The lease on the LAN: our Announce and Bye, and the network thread's half of reading theirs. */
  PresenceAnnouncer m_announcer;
  /** Who gets our Announce by unicast on a first contact, in which order, at which pace; reads m_announceClock. */
  SmartUnicastAnnounce m_unicastAnnounce;
  /** Single-shot, armed for m_unicastAnnounce's next due target. */
  QTimer m_unicastAnnounceTimer;
  /** Single-shot: the answers' wait after the own-subnet run's last address (ownSubnetRunEnded()). */
  QTimer m_ownSubnetRunEndTimer;
  QTimer m_searchAnswersTimer; /**< Single-shot: the answers' wait after the last address of every run of a search, or the next network's once ours went away. */
  QTimer m_searchReportTimer;  /**< Says the search again every second. */
  quint32 m_searchAsk{ 0 };    /**< The last search asked (requestBroadcast()). */
  SearchRunProgress::Phase m_searchPhase{ SearchRunProgress::Phase::None }; /**< Where it is; None: none reported. */
  bool m_ownSubnetRunGoing{ false }; /**< A search's own-subnet run started and has not ended nor been cut short. */
  int m_ownSubnetRunSent{ 0 };       /**< The addresses it announced to so far. */
  int m_ownSubnetRunAnswered{ 0 };   /**< The round's run addresses that answered since it started. */
  QList<KnownAddress> m_savedAnnounceRows; /**< The saved addresses Core passed (announceToSavedAddresses()), announced to at every round. */
  QHash<int, PeerLink::Class> m_interfaceClasses; /**< onAnnounceAccepted()'s cache, one entry per local interface index; cleared by setJoinedNetworks(). */
  /** Our own addresses in the last non-empty set of joined networks, sorted -- a different set restarts the Announce burst. */
  QStringList m_lastLocalAddresses;
  QList<Connection*> m_connections;
  /** Process-wide traffic/dial counters, or null when nobody asked for counting -- see setNetworkStats(). */
  NetworkStats* mp_networkStats{ Q_NULLPTR };

  /** Outbound attempts started and not yet settled either way, with what they were dialed for -- tracked whether or not anybody counts, since SmartDialer's in-flight slots and retries follow it. See settleDial(). */
  struct DialInFlight
  {
    DialReason reason;
    quint64 networkGeneration; /**< SmartDialer::networkGeneration() when it started. */
  };
  QHash<Connection*, DialInFlight> m_dialsInFlight;
  bool m_dialsSettledOwed{ false }; /**< reportWhenDialsSettle() asked while dials were in flight: settleDial() answers when the last one ends. */

  /** A connection test's own dial, outside m_dialsInFlight and SmartDialer: see startConnectionTestDial(). */
  struct ConnectionTestDial
  {
    QUuid testId;
    QElapsedTimer clock;        /**< Started with the dial. */
    qint64 connectMsecs{ -1 };  /**< Elapsed at the TCP connect; -1 before. */
    bool isLinked{ false };     /**< connectionTestDialed() was emitted: an end from here on is connectionTestLinkEnded(). */
  };
  QHash<Connection*, ConnectionTestDial> m_connectionTestDials;
  /** A connection test's dial that went unanswered, kept while the bridge tries an old HELLO at its address (keyed by NetworkAddress::toString()). */
  struct LegacyConnectionTest
  {
    QUuid testId;
    DialEndFacts facts;         /**< The native dial's, reported if the old HELLO fails too. */
    qint64 connectMsecs{ -1 };
  };
  QHash<QString, LegacyConnectionTest> m_legacyConnectionTests;

  /** @brief A connection test's address chosen: refused at the doors every dial meets, found linked already, or dialed once. */
  void dialForConnectionTest( const QUuid& test_id, const NetworkAddress& network_address );
  /** @brief A connection test's dial that ended unlinked: the old HELLO tried with the bridge, else connectionTestDialEnded(). */
  void endConnectionTestDial( const ConnectionTestDial& dial, const NetworkAddress& network_address, const DialEndFacts& facts );
  /** @brief connectionTestDialed() once, for a test's own connection that resolveIdentity() just made a link of. */
  void noteConnectionTestLinked( Connection* connection, VNumber user_id, quint64 link_id );

  /** The last non-empty set of network ids setJoinedNetworks() saw, sorted; empty before the first. */
  QStringList m_lastJoinedNetworkIds;

  /** The monotonic clock SmartDialer reads, started with this manager. */
  QElapsedTimer m_dialClock;

  /** Decides when each native dial starts; this manager only states facts and acts. */
  SmartDialer m_dialer;

  /** The monotonic clock SmartSilenceJudge reads, started with this manager. */
  QElapsedTimer m_silenceJudgeClock;

  /** Decides whether a silent peer is the peer or us; this manager states the facts and carries out the verdicts. */
  SmartSilenceJudge m_silenceJudge;

  /** "Not responding" reports held back -- Core never heard them -- while a judgment is open or the interface is in "me". */
  QSet<Connection*> m_heldNotResponding;
  QSet<VNumber> m_heardInBroadcast; /**< Users Core says are heard in broadcast -- see setHeardInBroadcast(); bounded by Core's user rows. */

  /** The keepalive numbers read live by the tick's schedule -- see setKeepaliveConfig(). */
  KeepaliveConfig m_keepaliveConfig;

  /** Single-shot, armed for SmartDialer's next due entry; the tick is the fallback. */
  QTimer m_dialTimer;

  /** Connections counted as established, so a close is counted exactly once: ConnectionSocket clears its own handshake flag on the way out, too early to read it here. */
  QSet<Connection*> m_countedEstablishedConnections;

  /** Since the previous onTickEvent() on this thread -- the gap NetworkStats turns into a lateness. */
  QElapsedTimer m_sinceLastTick;

  bool m_isDiscoveryEnabled{ true }; /**< See setDiscoveryEnabled(). */

  NetworkLimitsConfig m_networkLimitsConfig; /**< See setNetworkLimitsConfig(). */
  int m_maxIdentifiedLinks{ OpenFileLimit::automaticMaxIdentifiedLinks( OpenFileLimit::softLimit() ) }; /**< See maxIdentifiedLinks(). */
  QSet<Connection*> m_otherKeyLinks; /**< Ready links not proving their user's pinned key: what `maxOtherKeyLinksPerUser` counts. */
  quint64 m_linkLimitRefusals{ 0 }; /**< Links refused by a link limit since start: the first and every hundredth are warned about. */
  QSet<Connection*> m_closingConnections; /**< Already sent a duplicate-connection or retired-link Bye, awaiting its own async close -- excluded from further duplicate resolution so a losing connection is never re-sent Bye, and can never be mistaken for the survivor, while it lingers in m_connections. Its close never emits peerDisconnected(). */
  QSet<Connection*> m_closingPeerLinks; /**< Links closePeerLinks() sent its Bye on: in m_closingConnections too, so nothing more leaves on them, yet never losing duplicates -- they keep their peer announced until they end, and the last to end tells it offline. */
  QSet<Connection*> m_retiringConnections; /**< Links being retired by LinkRetire, proposed by either side: still open and delivering, chosen by sendMessage() only when no other link to that peer is usable. */
  QHash<Connection*, int> m_retireAckWaitTicks; /**< Links this side proposed to retire, with the ticks spent so far waiting for LinkRetireAck -- see proposeRetiringRedundantLinks(). */
  int m_tickCount{ 0 }; /**< Ticks since construction, pacing probeRttOnPeersWithSeveralLinks(). */
  quint64 m_linksUpCount{ 0 }; /**< Every link that came up: what orders PeerLink::upOrder. */
  QHash<Connection*, PeerLink> m_linkDescriptions; /**< Every link announced by linkUp() and not yet reported down, with its description -- see describeLink(). */
  QSet<Connection*> m_lingeringConnections; /**< Connections forgotten by this manager whose close waits for the peer's end after our Bye -- see releaseConnection(). */
  QSet<Connection*> m_pendingRetireAcks; /**< Links the peer proposed to retire whose LinkRetireAck waits for another usable link to that peer -- see onLinkRetireReceived(). */
  QList<std::pair<NetworkAddress, VNumber>> m_retiredLinkAddresses; /**< Addresses of retired links and the peer each led to -- see rememberRetiredLinkAddress(). A few entries at most, so a list. */
  QList<NetworkAddress> m_blockedAddresses; /**< See blockAddress()/unblockAddress()/blockedAddresses()/isAddressBlocked(). Checked by attemptConnectionTo()/onIncomingSocketDescriptor(); in-memory only. */
  QList<HostToContact> m_hostsToContact; /**< See setHostsToContact(). */
  QList<HostToContact> m_addedHosts; /**< See setAddedHosts(). */
  int m_roundUnicastsLost{ 0 }; /**< This round's unicast Announces the socket did not write whole: said in one line at the end, reportRoundUnicastsLost(). */
  SmartHelloRefusals m_helloRefusals; /**< Inbound Hellos that did not open, per host -- see onConnectionHelloNotOpened(). */
  QElapsedTimer m_helloRefusalClock; /**< The monotonic clock m_helloRefusals reads, started with this manager. */
  SmartOtherPasswordHosts m_otherPasswordHosts; /**< Computers under another network password, on any network -- see noteOtherPassword(). */
  QElapsedTimer m_otherPasswordClock; /**< The monotonic clock m_otherPasswordHosts and m_ownPasswordHosts read. */
  SmartOtherPasswordHosts m_ownPasswordHosts; /**< Computers under our own saved password while it does not apply: the same counting, in memory only. */
  SmartLocalNetworkReach m_localNetworkReach; /**< Whether every discovery broadcast is refused as unreachable -- see onDiscoveryDatagramReady(). */
  QElapsedTimer m_localNetworkClock; /**< The monotonic clock m_localNetworkReach reads. */
  bool m_isLocalNetworkRefusedPublished{ false }; /**< What localNetworkUnreachableChanged() said last. */
  ListedHostsPolicy m_listedHosts; /**< See setListedHostsPolicy(); its name lookups are noted by lookUpHost(), forgotten by stop(). */
  ListedHostsPolicy m_contactedHosts; /**< Every hosts-to-contact line, the user's and the administrator's, for its matching only (answersAnnounceFrom()); its name lookups noted with m_listedHosts'. */
  QList<NetworkAddress> m_announceTargets; /**< The `udp` hosts to contact, looked up in this round: every Announce that asks to be dialed goes to each (onNewHereAnnounced()). */
  SmartNewcomerDials m_newcomerDials; /**< The budget of dials to identities not yet known -- see isNewcomerDialAllowed(). */
  QSet<QUuid> m_linkedPeerUuids; /**< Every peer that proved its identity on a link of this manager: not a newcomer any more. */
  QElapsedTimer m_newcomerDialClock; /**< The monotonic clock m_newcomerDials reads. */
  QHash<int, QString> m_joinedInterfaceNetworks; /**< Each joined interface's index and its network (its id, or its name while it has none): the 5.x group's interfaces. */
  QSet<QString> m_legacyGroupJoinFailuresLogged; /**< The networks a failed join of the 5.x group was said for, once each. */
  QList<QNetworkAddressEntry> m_ownSubnets; /**< Our joined networks' address entries (setJoinedNetworks()), what a search's own-subnet run sweeps: the same interfaces the presence datagrams leave from. */
  AnnounceConfig m_searchAnnounceConfig; /**< The numbers a search's own-subnet run is sized by (`announceOwnSubnetRadius`, `announceSearchMediumNetworks`, `announceSearchFarNetworks`; setAnnounceConfig()). */
  bool m_ownSubnetRunArmed{ false }; /**< A search asked for the own-subnet run: started when its "new here" Announce leaves (onNewHereAnnounced()). */
  bool m_roundAsked{ false }; /**< The current round of unicast Announces was opened by a person's search, not by a start or a restart: only then does the old BEE-BEEP ride (legacyRidesRoundUnicast()). */
  SearchDistance m_armedSearchDistance{ SearchDistance::Near }; /**< The widest distance asked since the run was last armed: two searches before the Announce leaves are one, at the farther. */
  SearchDistance m_runningSearchDistance{ SearchDistance::Near }; /**< The distance of the own-subnet run in progress: a farther search adds only what lies beyond it (startOwnSubnetRun()). */
  int m_subnetLinesMaxNetworks{ AnnounceConfig().subnetLinesMaxNetworks }; /**< `announceSubnetLinesMaxNetworks` (setAnnounceConfig()). */
  bool m_subnetLinesReported{ false }; /**< What the subnet lines cover was logged, once per network thread. */
  QSet<QString> m_unicastAnnouncedAddresses; /**< Peers (NetworkAddress::toString()) whose last Announce worth a dial was sent to one of our own addresses, recorded on the dial's Connection by startDial(). */
  QHash<QString, QString> m_hostNamesByAddress; /**< A looked-up address (NetworkAddress::toString()) and the name it came from, recorded on the dial's Connection by startDial(). A few entries, one per name ever dialed. */
  quint64 m_hostLookupRound{ 0 }; /**< Bumped by stop(): see lookUpHost(). */
  quint64 m_contactRound{ 0 }; /**< Bumped by contactHosts(): a `udp` host looked up for an older round is not added to m_announceTargets. */

  /** @brief Records whether the discovery port is held by another program; emits discoveryPortBusyChanged() on a change. */
  void setDiscoveryPortBusy( bool busy );
  /** @brief On the tick: binds the busy discovery port again every c_discoveryRebindTicks, clearing the state once it binds. */
  void retryBusyDiscoveryPort();

  quint16 m_defaultListenPort{ NetworkDefaults::c_listenerPort };
  quint16 m_listenPort{ 0 };
  NetworkStartProblem m_lastStartProblem{ NetworkStartProblem::None }; /**< See lastStartProblem(). */
  quint16 m_broadcastPort{ 0 }; /**< The discovery port start() bound; the default port of a `udp` host to contact. */
  bool m_discoveryPortBusy{ false }; /**< Another program held the discovery port at the last bind: retried every c_discoveryRebindTicks. */
  int m_ticksSinceDiscoveryRebind{ 0 }; /**< Ticks since the last bind of the busy discovery port was tried. */

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  LegacyManager* mp_legacyManager = Q_NULLPTR;      // child of this, so it moves thread along with it
  LegacyInboundSniffer* mp_legacySniffer = Q_NULLPTR; // likewise
  QList<NetworkAddress> m_legacyAddresses; /**< Addresses known to speak the old protocol (saved as Legacy, or confirmed this run): connectToAddress() dials them legacy. */
  QList<NetworkAddress> m_otherProtocolTriedAddresses; /**< Addresses where one protocol failed and the other was already tried this run (either direction): no further retry until a handshake succeeds there. */
  QSet<QString> m_legacyPasswordRefusedAddresses; /**< 5.x addresses (NetworkAddress::toString()) refused for the network password this run: never dialed again, only dialing in (onLegacyOutboundRefusedForPassword()). Only handshakes add entries. */
  QSet<QString> m_legacyDialSkipsLogged;        /**< "address|cause" already logged by logLegacyDialSkippedOnce(); bounded, emptied when full. */
  SmartLegacyBeep m_legacyBeep;                 /**< When the old datagram goes again, and whether a 5.x datagram was heard this run (sendLegacyBeep()). */
  QElapsedTimer m_legacyAnswerClock;            /**< The monotonic clock m_legacyBeep's answers read. */
  QSet<QString> m_legacyInboundRefusedLogged;   /**< Hosts whose dial in under another password was logged this run (onLegacyInboundRefusedForPassword()); bounded, emptied by stop(). */

  void attemptLegacyConnectionTo( const NetworkAddress& network_address, const CircleList& last_declared = CircleList() );
#endif
};

// Inline Functions
inline bool NetworkManager::isActive() const noexcept { return m_listenPort != 0; }
inline bool NetworkManager::isDark() const noexcept { return m_isDark; }
inline int NetworkManager::connectionCount() const noexcept { return m_connections.size(); }
inline quint16 NetworkManager::defaultListenPort() const noexcept { return m_defaultListenPort; }
inline void NetworkManager::setDefaultListenPort( quint16 port ) noexcept { m_defaultListenPort = port; }
inline void NetworkManager::setDiscoveryEnabled( bool enabled ) noexcept { m_isDiscoveryEnabled = enabled; }
inline bool NetworkManager::isDiscoveryEnabled() const noexcept { return m_isDiscoveryEnabled; }
inline quint16 NetworkManager::listenPort() const noexcept { return m_listenPort; }
inline NetworkStartProblem NetworkManager::lastStartProblem() const noexcept { return m_lastStartProblem; }

#endif // MM_NETWORKMANAGER_H
