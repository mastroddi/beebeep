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

#ifndef MM_BLUETOOTHMANAGER_H
#define MM_BLUETOOTHMANAGER_H

#include "BluetoothLinkStart.h"
#include "BluetoothBeaconMap.h"
#include "BluetoothConnection.h"
#include "BluetoothHelloStampGuard.h"
#include "AnnounceCounter.h"
#include "BluetoothMeshFraming.h"
#include "BluetoothSearchProblem.h"
#include "SearchAskedBy.h"
#include "CompactMeshRouter.h"
#include "CoreTypes.h"
#include "MeshConfig.h"
#include "Message.h"
#include "NetworkPasswordKeys.h"
#include "PeerLink.h"
#include "SmartBluetoothDutyCycle.h"
#include "SmartBluetoothMeshLinks.h"
#include "SmartBluetoothReadQueue.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QUuid>

#include <functional>

class LinkStaticKeyInterface;
class MeshStats;
class SecurityManager;
class BluetoothPeripheralBackendInterface;
class BluetoothCentralBackendInterface;
class BluetoothLinkInterface;
class QTimer;

/**
 * @class BluetoothManager
 * @brief The Core-facing owner of the Bluetooth transport, mirroring NetworkManager as closely as the transport allows.
 *
 * Owns the set of live BluetoothConnection*, one per established GATT
 * link, created the moment either backend reports
 * BluetoothLinkObserverInterface::onLinkEstablished(). Exposes the same
 * four already-transport-agnostic signals/slot `NetworkManager` uses
 * (`identityResolutionRequested`/`resolveIdentity`,
 * `peerConnected`/`peerDisconnected`, `newMessage`, `sendMessage`) so
 * `Core` can wire them the same way.
 *
 * **Dependency-injected backends, not owned concrete classes**: unlike
 * `NetworkManager` owning `NetworkServer`/`NetworkBroadcaster` as value
 * members (trivially loopback-testable), `BluetoothAdvertiser`/
 * `BluetoothDiscoverer` wrap real, unfakeable Qt Bluetooth LE API surface
 * (see `BluetoothPeripheralBackendInterface`'s own doc comment). Taking
 * `BluetoothPeripheralBackendInterface&`/`BluetoothCentralBackendInterface&` references
 * instead lets this class's own dedup/routing logic be fully tested
 * against in-memory fakes, with the real adapters substituted only once
 * actually wired into `ServiceHost`.
 *
 * **Per-pair link dedup**: since both ends always advertise and scan
 * simultaneously, two peers can end up dialing each other at nearly the
 * same time, producing two independent links to the same eventual
 * `userId` -- one where this installation is central, one where it is
 * peripheral. Resolved without any coordination, by comparing the two
 * peers' own `QUuid`s, the way `NetworkManager`'s TCP link retirement
 * also lets the smaller uuid decide: whichever sorts first is expected to
 * be central for the pair, and the connection matching that expectation
 * survives. Only two links proving the same static key are such a pair:
 * a link proving another key is another installation behind the same
 * uuid, kept beside the first and never evicting it.
 *
 * **Deliberately the loser's GATT link is never closed**: the two links of
 * a pair ride one LE connection between the two devices, and a stack may
 * end that connection when either is closed (BlueZ did, two seconds
 * later), the survivor with it. Its Message connection goes, with a Bye;
 * the link stays, unused, until the survivor's goes (removeConnection()
 * with LinkState::RidesSurvivor). An accepted link from a device this side
 * holds a dialed link to, that never spoke by its deadline, is kept the
 * same way: it is this side's own connection, reported back as a central
 * (Android's GATT server does so), and closing it would end the dial.
 *
 * **Always on the air** (setAlwaysOn()), beside a search: advertising
 * stays on and the scan follows SmartBluetoothDutyCycle's windows, dialing
 * nobody on sight. Each beacon id heard goes into a BluetoothBeaconMap: a
 * contact's renews them (nearbyHeard()), one never read is queued
 * (SmartBluetoothReadQueue) for a dial that reads its presence and hangs
 * up -- the reader hangs up first, so the other side's connection, which
 * waits for a Hello that never comes, goes with the link. Whose presence
 * it is, is not this class's to know: presenceRead() asks, and
 * setBeaconOwner() answers. **Deliberately no dial while a search runs**:
 * the search dials every device it hears already.
 *
 * **A link no search opened reveals this side only to a contact**: its
 * dialer dialed a beacon id it recognised (dialContact()), and its
 * acceptor holds back its own Identity until the dialer's is proved and
 * recognitionRequested() is answered with a user id -- otherwise the link
 * closes, and the dialer never learns who answered. Such a link is for
 * traffic: it closes after bluetoothIdleLinkSecs without a Message either
 * way. A link of a search behaves as it always has.
 *
 * **The mesh pair floods compact envelopes** (CompactMeshRouter): a link
 * joins the mesh once its mesh pair is subscribed and it is either
 * announced by linkUp() or bare, whichever comes last, and gets the
 * router's store at once; each frame put together on it goes to the
 * router, an envelope seen for the first time is handed out with
 * meshEnvelopeReceived() -- only whoever holds the keys can tell whether it
 * is this device's -- and the relays leave at their due time. Power saving
 * relays nothing but this device's own envelopes
 * (CompactMeshRouter::setRelaying()). Counted in MeshStats (setMeshStats()).
 *
 * **A bare link carries the mesh alone**, no Message connection: a read
 * kept instead of hung up, a dial for the mesh to a neighbour read already,
 * a link accepted (its connection is made at its first Message chunk: the
 * dialer speaks first), a traffic link gone idle while in the mesh
 * (LinkByeReason::ConnectionIdle). SmartBluetoothMeshLinks chooses whom and
 * how many (bluetoothMeshLinks); the subscription is the dialer's "kept for
 * the mesh" (BluetoothLinkInterface::subscribeMesh()), so the acceptor
 * closes a bare link not subscribed within bluetoothReadTimeoutMsecs, and
 * one subscribing past the cap. **A connection's end never takes a link
 * that is in the mesh**, but for a link closed on purpose (closeLink(),
 * closePeerLinks(), a duplicate). dialContact() starts its handshake on a
 * mesh link this side dialed to the contact. A mesh link this side dialed
 * goes with its beacon id (at most a rotation): the neighbour is read again
 * under its new one, and kept again.
 */
class BluetoothManager : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the manager around already-existing backend instances.
   * @param security_manager Shared crypto engine, forwarded to every BluetoothConnection. Not owned; must outlive this instance.
   * @param static_key This installation's static key, forwarded to every BluetoothConnection. Not owned; must outlive this instance.
   * @param local_private_uuid This host's own persistent identity, forwarded to every BluetoothConnection.
   * @param peripheral_backend Advertise/accept-link backend. Not owned; must outlive this instance.
   * @param central_backend Scan/dial-out backend. Not owned; must outlive this instance.
   * @param connection_config Per-connection policy, forwarded to every BluetoothConnection.
   * @param parent Optional QObject parent.
   */
  explicit BluetoothManager( SecurityManager& security_manager,
                             const LinkStaticKeyInterface& static_key,
                             const QUuid& local_private_uuid,
                             BluetoothPeripheralBackendInterface& peripheral_backend,
                             BluetoothCentralBackendInterface& central_backend,
                             const BluetoothConnectionSocketConfig& connection_config = BluetoothConnectionSocketConfig(),
                             QObject* parent = Q_NULLPTR );
  ~BluetoothManager() override;

  /**
   * @brief Starts advertising and scanning, so either side of a peer relationship can find the other first.
   *
   * With a network password set, the first call derives its Hello key
   * (one PBKDF2, NetworkPasswordKeys) before anything else: no link
   * exists without it, and a failed derivation searches for nothing.
   *
   * Reports searchProblem() BluetoothSearchProblem::None first, then the
   * cause of a failure: at once (the keys, a backend that refused) or later
   * (a backend's onSearchProblem()).
   * @param asked_by Who started the search, named in the line that opens it.
   * @return True if the keys (when needed) were derived and both backends reported starting successfully; false too when held for a change of the air still running (changeAir()).
   */
  bool startSearching( SearchAskedBy asked_by );

  /**
   * @brief Stops advertising and scanning. Already-established links are unaffected.
   */
  void stopSearching();

  [[nodiscard]] bool isSearching() const noexcept;
  [[nodiscard]] int connectionCount() const noexcept;
  /** @brief How many Message chunks came on a link never reported established (or already closed), each dropped with a warning: none on a backend that reports a link before its first chunk. */
  [[nodiscard]] int chunksOnUnknownLinks() const noexcept;

  /** @brief Takes the Bluetooth numbers of config: live from the next window, sighting or dial. */
  void setMeshConfig( const MeshConfig& config );

  /** @brief Where the mesh pair's traffic is counted -- Core's, surviving this manager; null counts nothing. Not owned. */
  void setMeshStats( MeshStats* p_mesh_stats ) noexcept;

  /** @brief Replaces the network password's slow step: a test makes it fail as the memory or the library would. Never called by the product; before a search. */
  void setMasterKeyDeriverForTesting( NetworkPasswordKeys::MasterKeyDeriver deriver );

  /** @brief How long always-on waits before it derives the network password's keys again after the want of memory: DialConfig::networkKeysRetryMsecs, the network's own. */
  void setPasswordKeysRetryMsecs( int msecs ) noexcept;

  /**
   * @brief Puts this device on the air without a search, or takes it off: advertising, the scan duty-cycled, the presence of every new beacon id read.
   *
   * On, the first call derives the network password's key as
   * startSearching() does: a peer may dial this device. Off, the reads in
   * flight are given up, and advertising and scan stop unless a search
   * runs; the links stay.
   * @return False when the key could not be derived or the advertiser refused, reported as a search's (searchProblem()), or when held for a change of the air still running (changeAir()); true when off.
   */
  bool setAlwaysOn( bool always_on );
  [[nodiscard]] bool isAlwaysOn() const noexcept;

  /**
   * @brief The adapter was switched off or on again (BluetoothAdapterWatch): the one place that leaves the air for it and comes back.
   *
   * Off: every link dropped with nothing written on it, the reason
   * PoweredOff, advertising and scan stopped and the scanner dropped, the
   * duty cycle at rest; always on stays wanted. On: PoweredOff cleared
   * (never a reason that outranks it, which the off never replaced) and,
   * when always on is wanted, back on the air as at a start -- a fresh
   * peripheral, a new scanner. A search that ran is not started again: it
   * was a window of its own.
   *
   * **A powered state said again tries once more what is still wanted**:
   * a start refused just after the adapter came on (Android may have no
   * service to offer yet) keeps always on wanted, and the adapter watch,
   * reading on while that problem stands, says "powered" again until the
   * start goes through. An off said again does nothing.
   */
  void setAdapterPowered( bool powered );
  [[nodiscard]] bool isAdapterPowered() const noexcept;
  /** @brief This machine has no adapter (true) or one has appeared (false), before setAdapterPowered() says what follows: "no adapter" is then the reason given, never "off". */
  void setAdapterAbsent( bool absent );

  /** @brief Whether the always-on scan is in a listening window, not resting. */
  [[nodiscard]] bool isScanListening() const noexcept;

  /** @brief What the always-on air knows of each beacon id heard. */
  [[nodiscard]] const BluetoothBeaconMap& beaconMap() const noexcept;

  /**
   * @brief Dials a contact recognised near by their beacon id, for traffic: the link comes up as any other (peerConnected()), or contactDialFailed().
   *
   * The dial is given up after bluetoothReadTimeoutMsecs, as a read's. On a
   * mesh link this side dialed to them, the handshake starts on it at once,
   * with no new link.
   * @param owner The contact, as setBeaconOwner() recognised them.
   * @param static_key Their pinned static key: the handshake is then Noise IK, sealed to it -- nothing in clear, and
   *        nobody but its holder answers. Empty: XX, answered only by a device that searches.
   * @return True too for a dial given up while it was being made (the adapter off meanwhile), contactDialFailed() said
   *         already. False, with nothing reported later, when they are not heard near, a dial to them is out already, or bluetoothMaxLinks are up.
   */
  bool dialContact( const QUuid& owner, const QByteArray& static_key = QByteArray() );

  /** @brief Why the last search is off the air, BluetoothSearchProblem::None while it is on or before any -- see searchProblem(). */
  [[nodiscard]] BluetoothSearchProblem lastSearchProblem() const noexcept;

  /**
   * @brief Sends message over link_id when it is still a ready link to user_id, else over any ready connection for user_id.
   * @param user_id The recipient.
   * @param message What to send.
   * @param link_id The link Core chose (its primary), 0 for any.
   * @param only_key Only over a link that proved this key: what is bound to one key must never reach another's link. Empty: any.
   * @return True if a ready connection for user_id existed and the send was handed off successfully.
   */
  bool sendMessage( VNumber user_id, const Message& message, quint64 link_id = 0, const QByteArray& only_key = QByteArray() );

  /**
   * @brief Writes one mesh frame on the mesh pair of the link sendMessage() would choose, cut to the link's MTU (BluetoothMeshFraming::chunks()).
   * @param user_id The peer.
   * @param frame A whole frame: its hop byte, then at most BluetoothMeshFraming::c_maxFrameSize bytes in all.
   * @param link_id The link Core chose, 0 for any.
   * @return False, counted as refused, when no ready link to user_id is left, the frame cannot travel or the link has no mesh pair.
   */
  bool sendMeshFrame( VNumber user_id, const QByteArray& frame, quint64 link_id = 0 );

  /**
   * @brief **Testing only** (the console's Debug `force_mesh_order`): this device's place in the mesh's order, whatever its beacon id.
   * @param order -1: below every neighbour (it dials them and keeps its reads for the mesh); 1: above every one (it never
   * does, and hangs up its reads); 0: the beacon ids decide again. A measurement needs a given side to hold a pair's mesh
   * link, which the random beacon ids leave to luck.
   */
  void forceMeshOrder( int order );

  /**
   * @brief Floods an envelope of this device's own on every mesh link up (CompactMeshRouter::send()); a Sealed one or a piece is also kept for the links that come later.
   * @param envelope A whole envelope or a piece, at most CompactMeshRouter::c_maxEnvelopeSize bytes.
   * @param hop_limit The hops it may make beyond the first: meshHopLimit, or meshPresenceHopLimit for a presence.
   * @return False, counted as refused, for an envelope that cannot travel; true with no link up too.
   */
  bool sendMeshEnvelope( const QByteArray& envelope, int hop_limit );

  /** @brief The mesh's router: what it has seen, stored and waits to relay. */
  [[nodiscard]] const CompactMeshRouter& meshRouter() const noexcept;

public slots:
  /**
   * @brief Advances every live connection's own tick-driven bookkeeping (keepalive, wait-for-identity timeout).
   */
  void onTickEvent();

  /**
   * @brief The static keys whose IK handshake is answered, each with the greatest stamp its message 1 carried (Core::bluetoothAnswerableKeysChanged()); none until Core says.
   *
   * A record this side raised since and Core has not persisted yet is kept:
   * a record never goes down here (BluetoothHelloStampGuard).
   */
  void setAnswerableKeys( const QHash<QByteArray, quint64>& stamp_records );

  /**
   * @brief Whether a stranger's XX handshake is answered with no search running (Core::bluetoothAnswersStrangersChanged()); false until Core says.
   *
   * The handshake alone: who the link becomes is still Core's answer to
   * recognitionRequested(), and this side's Identity waits for it.
   */
  void setAnswersStrangers( bool answers_strangers );

  /**
   * @brief The counter this installation's IK message 1s are stamped from: one per start of the Bluetooth thread (Core::takeBluetoothHelloCounter()).
   *
   * Unset, a counter started at zero stamps them, which grows within this
   * run only: for a test fixture.
   */
  void setHelloStampCounter( const AnnounceCounter& counter );

  /**
   * @brief This node's wall clock in epoch milliseconds while Core trusts it, -1 while it does not (Core::bluetoothWallClockSynced()): the mesh router judges public packets' freshness by it.
   *
   * Taken as an offset from this thread's monotonic clock at the moment it
   * arrives, so it is sent again at every tick of Core's: that clock stops
   * while the machine sleeps and the wall clock does not.
   */
  void setTrustedWallClock( qint64 trusted_epoch_msecs );

  /** @brief Whether this phone relays venues' announcements: only while its person hears them (CompactMeshRouter::setRelaysVenues()); off until told. */
  void setRelaysVenues( bool relays_venues );

  /**
   * @brief Answers a pending identityResolutionRequested(), resolving connection's peer to user_id (or ID_INVALID to reject).
   */
  void resolveIdentity( BluetoothConnection* connection, VNumber user_id );

  /**
   * @brief Closes one Bluetooth link to a peer with a Bye -- the console's close_link for a Bluetooth link.
   *
   * Reported like any link that goes away: linkDown(), and peerDisconnected()
   * only if no other link to the peer is left. A no-op for an unknown link.
   */
  void closeLink( VNumber user_id, quint64 link_id );

  /**
   * @brief Closes every Bluetooth link to user_id with a Bye carrying reason -- Core::closePeerLinksRequested().
   *
   * Reported as closeLink() reports one: linkDown() for each, then
   * peerDisconnected(). A no-op for a peer with no link. With only_key,
   * only the links that proved it.
   */
  void closePeerLinks( VNumber user_id, LinkByeReason reason, const QByteArray& only_key = QByteArray() );

  /**
   * @brief Closes every Bluetooth link, each connection with a Bye -- Core::bluetoothLinksCloseRequested(), a suspend.
   *
   * The Message connections, the links kept for the mesh alone and the
   * reads, with the dials not answered yet: none is left to write on from
   * this call on, before any backend reports a link gone. Reported as
   * closeLink() reports one. Searching and the always-on air are left as
   * they are: the next window builds the links again.
   */
  void closeAllLinks();

  /**
   * @brief Answers presenceRead(): key's presence is owner's, or a stranger's for a null owner.
   *
   * A contact recognised is reported with nearbyHeard() at once; a stranger
   * is not read again before the beacon id expires. owner_static_key is
   * the owner's pinned key: a search's dial on sight to that device is
   * then Noise IK, answered by the contact whether it searches or not, and
   * nothing of ours in clear.
   */
  void setBeaconOwner( const QByteArray& key, const QUuid& owner, const QByteArray& owner_static_key = QByteArray() );

  /** @brief Forgets every beacon id owner was recognised by -- a contact removed, blocked or with a new key: heard again, they are read again. */
  void forgetBeaconOwner( const QUuid& owner );

  /** @brief What this device puts on the air for the always-on air to read: the beacon id of its scan response, and the presence served behind it; both empty for nobody. */
  void setOwnPresence( const QByteArray& beacon_id, const QByteArray& presence );

  /** @brief What is given to be read while a search runs, wherever setOwnPresence() left nothing: a contact always on that dials the searcher knows whom it met. Gone with the search; never a beacon id, so the advertisement says no more. */
  void setSearchPresence( const QByteArray& presence );

  /** @brief The system's power saving went on or off: the scan rests longer while it is on. */
  void setPowerSaving( bool is_power_saving );

signals:
  /**
   * @brief The presence behind a beacon id never read was read: whoever knows the contacts' keys answers with setBeaconOwner().
   * @param key BluetoothBeaconMap::keyOf() of the sighting.
   * @param presence The value read: a Tagged envelope, untrusted.
   * @param rssi The signal it was last heard with, dBm.
   */
  void presenceRead( const QByteArray& key, const QByteArray& presence, int rssi );

  /**
   * @brief A contact recognised by its beacon id was heard one hop away: a hint that they are near, never a proof.
   *
   * **Deliberately at most once every third of bluetoothNearbyLeaseSecs
   * per contact**: an advertisement comes several times a second, and a
   * claim that lives a lease long is renewed by fewer.
   * @param owner The contact.
   * @param key The beacon id's key it was heard by.
   * @param rssi The signal, dBm.
   */
  void nearbyHeard( const QUuid& owner, const QByteArray& key, int rssi );

  /**
   * @brief owner is near, with no beacon of theirs recognised: a link still up proved them by static_key in its last handshake.
   *
   * Emitted when their connection ends and the link stays for the mesh,
   * then as nearbyHeard()'s renewals. dialContact() starts on that link.
   */
  void linkPersonNearby( const QUuid& owner, const QByteArray& static_key );

  /** @brief A dialContact() never became a link: refused by either side, unanswered in time, or the contact out of range. */
  void contactDialFailed( const QUuid& owner );

  /**
   * @brief A mesh frame carried an envelope seen for the first time: whoever holds the keys tells whether it is for this device.
   * @param envelope A compact envelope or a piece, untrusted.
   * @param hops_left The hops it had left as it arrived, at most meshHopLimit.
   */
  void meshEnvelopeReceived( const QByteArray& envelope, int hops_left );

  /**
   * @brief As identityResolutionRequested(), for a link no search opened, whose acceptor this side is: answer with resolveIdentity(), a user id only for a contact allowed to recognise this device.
   *
   * This side's Identity is held back until then: a user id sends it and
   * goes on as identityResolutionRequested()'s would; ID_INVALID closes
   * the link with this side unnamed. **And for a link this side started to
   * a person it knows** (BluetoothLinkStart::Us): started_by says which.
   */
  void recognitionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection, const QByteArray& peer_run_id,
                             BluetoothLinkStart started_by );

  /**
   * @brief Emitted once a connection's peer has proven its QUuid, asking whoever owns the user repository to resolve it to a userId.
   * @param peer_uuid The peer's own persistent identity.
   * @param peer_static_key The static key the link's handshake proved the peer holds -- see NetworkManager::identityResolutionRequested().
   * @param connection Opaque token, passed back unchanged to resolveIdentity().
   * @param peer_run_id The run id the peer's Hello carried (BluetoothConnectionSocket::peerRunId()), empty from a build before it.
   */
  void identityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection, const QByteArray& peer_run_id );

  /**
   * @brief An IK message 1 from static_key opened with a stamp greater than its record, now raised to stamp: Core persists it beside the pinned key, so a replay is refused after a restart too.
   */
  void helloStampAdmitted( const QByteArray& static_key, quint64 stamp );

  /**
   * @brief Emitted for every application Message received from an already-identified peer, over either backend role.
   */
  void newMessage( VNumber user_id, const Message& message, const QByteArray& link_key );

  /**
   * @brief Emitted for a well-formed post-handshake frame whose Message::Type value this build doesn't recognize, from an already-identified peer -- mirrors NetworkManager::newUnsupportedMessageType() exactly, same reasoning.
   */
  void newUnsupportedMessageType( VNumber user_id, qint32 raw_type_value );

  /**
   * @brief Emitted once a peer is both handshake-complete and identified, and won any per-pair dedup race.
   */
  void peerConnected( VNumber user_id );

  /**
   * @brief Emitted once the last announced link to a peer goes away -- never for a dedup loser or a replaced link while another link to the peer stays.
   */
  void peerDisconnected( VNumber user_id );

  /**
   * @brief A Bluetooth link to user_id became ready and stays -- PeerLink::Class::Bluetooth, an id this manager minted (no retire negotiation runs over Bluetooth, so the peer never needs to know it) and no addresses.
   *
   * Emitted before peerConnected() for the peer's first link, and for the
   * survivor that replaces an announced link after a dual-role duplicate.
   */
  void linkUp( VNumber user_id, const PeerLink& link );

  /** @brief A link previously reported by linkUp() is gone -- emitted before peerDisconnected() when it was the peer's last one. */
  void linkDown( VNumber user_id, quint64 link_id );

  /** @brief A link reported by linkUp() has stopped answering -- see NetworkManager::linkNotResponding(), same rule and same meaning on this transport. */
  void linkNotResponding( VNumber user_id, quint64 link_id );

  /** @brief A link that had stopped answering has said something. */
  void linkRespondingAgain( VNumber user_id, quint64 link_id );

  /**
   * @brief lastSearchProblem() changed: None as a search starts, then why it is off the air.
   *
   * **Deliberately the most telling cause, not the first**: the two
   * backends may name one fact differently (an adapter switched off is
   * "powered off" to the scan and may be "no adapter" to the advertiser),
   * so a cause replaces the kept one only when it tells more, in the
   * order PasswordKeys, PoweredOff, Permission, LocationOff, NoAdapter,
   * Refused -- all a refused start knows.
   */
  void searchProblem( BluetoothSearchProblem problem );

private:
  class PeripheralObserver;
  class CentralObserver;

  /**
   * @brief Runs a change of what is on the air -- a search, always on, the adapter, a scan window -- and holds those that come meanwhile until it has ended, in their order.
   *
   * **Deliberately one at a time**: on Windows Qt turns this thread's event
   * loop while a backend starts (it waits for the adapter), so a stop, or
   * the adapter going off, may arrive inside the start. Run there, the stop
   * would find nothing to stop and the start go on after it, and the
   * scanner be dropped under its own start.
   * @param change Run before this returns, unless another change is running: then when that one ends.
   */
  void changeAir( std::function<void()> change );
  /** @brief startSearching()'s work, as one change of the air. */
  bool startSearchingNow( SearchAskedBy asked_by );
  /** @brief stopSearching()'s work, as one change of the air. */
  void stopSearchingNow();
  /** @brief setAlwaysOn()'s work, as part of a change of the air. */
  bool setAlwaysOnNow( bool always_on );
  /** @brief setAdapterPowered()'s work, as one change of the air. */
  void setAdapterPoweredNow( bool powered );
  /** @brief setAdapterAbsent()'s work, as one change of the air. */
  void setAdapterAbsentNow( bool absent );

  void handleLinkEstablished( BluetoothLinkInterface& link, bool is_central );
  void handleChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk );
  void handleLinkClosed( BluetoothLinkInterface& link );
  void handleBeaconHeard( const QString& device_key, const QByteArray& beacon_id, int rssi );
  /**
   * @brief A search's question before its dial on sight: whether device_key is dialed now.
   *
   * **A device with a beacon id is read before it is dialed**: dialed on
   * sight, a contact who is not searching takes the XX for a stranger's
   * and refuses it. Read, a contact is dialed by IK and a stranger by XX,
   * on the read's own link (startOnSearchReadLink()). Dialed now: a device
   * with no beacon id, read on the link of this dial (readsOnSightLink()), and one read already. Never again in this search:
   * one that refused it (m_readFirst), unless a read since says a contact.
   * Not before a pause: one whose last dial on sight failed (m_failedOnSight).
   */
  [[nodiscard]] bool answersDialOnSight( const QString& device_key, const QByteArray& beacon_id ) const;
  /** @brief Core's verdict on a presence a search read: the link that read it starts the connection, IK to a contact, XX to a stranger. */
  void startOnSearchReadLink( const QByteArray& key, const QByteArray& owner_static_key );
  /**
   * @brief Core's verdict on a presence the always-on air read: a stranger's closes the link that read it; a contact's
   * holds it bluetoothReadVerdictHoldMsecs for Core's dial, which starts IK there (dialContact()), then closes it.
   */
  void holdOrCloseReadLink( const QByteArray& key, const QByteArray& owner_static_key );
  void handlePresenceRead( BluetoothLinkInterface& link, const QByteArray& value );
  /**
   * @brief A search's dial on sight answered: whether the device's presence is now being read on link, before any handshake.
   *
   * A device with no beacon id on the air (a Mac, an iPhone, a Linux
   * desktop) cannot be told apart before the dial. An XX at once, and a
   * contact who is not searching takes it for a stranger's and refuses it;
   * so its presence says first which handshake it is. **Never a second
   * dial**: the same link carries the read and the connection.
   */
  [[nodiscard]] bool readsOnSightLink( BluetoothLinkInterface& link, const QString& device_key );
  /**
   * @brief A search's read gave nothing, or no answer came: the device is met by XX on link, as a stranger is.
   *
   * Whoever only searches has no presence, and who it is comes from the
   * handshake. **On the link that is up**: closed, it would be dialed again
   * a moment later.
   */
  void meetWithNoPresence( BluetoothLinkInterface& link );
  /** @brief On BlueZ, whether the device read on link talks meanwhile on a link of its own: link then rides it. **A second connection could win over that one** and end with a dial BlueZ never answered. */
  [[nodiscard]] bool ridesTheirTalk( BluetoothLinkInterface& link );
  void handleDialFailed( const QString& device_key );
  void handleMeshChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk );
  void handleMeshSubscribed( BluetoothLinkInterface& link );
  /** @brief The central of an accepted link subscribed to the Message notify characteristic: a start waiting for it goes now. */
  void handleMessageSubscribed( BluetoothLinkInterface& link );
  /** @brief The link's MTU exchange ended after the link was made: its Message connection, if any, writes as much as the new MTU allows from the next frame. */
  void handleLinkMtuChanged( BluetoothLinkInterface& link );
  /** @brief link, which lets its writes out by the clock, takes frames again: its connection's waiting ones go. */
  void handleLinkTakesFrames( BluetoothLinkInterface& link );

  /**
   * @brief The one decision on a write the stack lost on link: a Message connection on it goes with the whole link; a mesh write's loss, or one on a mesh-only link, keeps it.
   *
   * **Deliberately the link, not only the connection**: the Message stream
   * has no way back into step after a missing chunk, and a Bye written on it
   * would land in the peer's broken stream; only the link's close reaches the
   * peer. The mesh framing marks each frame's first chunk, so a mesh-only
   * link loses one frame and goes on.
   */
  void handleWriteLost( BluetoothLinkInterface& link, const QBluetoothUuid& characteristic );

  /** @brief The ready connection to user_id over link_id when it is still one, else any ready one; null for none. */
  [[nodiscard]] BluetoothConnection* readyConnection( VNumber user_id, quint64 link_id, const QByteArray& only_key = QByteArray() ) const;

  /** @brief Derives the network password's Hello key once, when there is a password; false when it could not be. */
  bool deriveHelloSeal();
  /** @brief Gives this manager's observers to both backends. */
  void observeBackends();

  /** @brief Starts a listening window of the always-on scan, as long as the cycle says. */
  void startScanWindow();
  /** @brief A window of the always-on scan ended: the next one, listening or resting. */
  void onScanTimer();
  /** @brief A fact of the cycle changed: a resting scan listens at once when the cycle has become one without rest. */
  void reconsiderScan();
  [[nodiscard]] SmartBluetoothDutyCycle::Facts dutyCycleFacts() const;
  /** @brief A Message link carried something now. */
  void noteTraffic();

  /** @brief Dials what the read queue gives now, then what the queue of dials for the mesh gives, and arms the dial timer for what comes next. */
  void dialQueued();
  /** @brief Whether a search or always on is running, the adapter on: what any dial of the queues needs. */
  [[nodiscard]] bool isOnTheAir() const noexcept;
  /** @brief The dial to device_key, given up from inside its own making (the event loop turned there), is taken back now that the backend knows it. */
  void dropDialGivenUp( const QString& device_key );
  /** @brief The dial timer fired: gives up the reads and the dials for the mesh past their deadline, then dials. */
  void onReadTimer();
  /** @brief Ends the read dialed to device_key: answered (non-empty value) or failed; returns its beacon map key, empty for none. */
  QByteArray endRead( const QString& device_key, bool failed );
  /** @brief Gives up every read and dial for the mesh in flight: their dials cancelled, the reads' links closed; with keep_on_sight, not the reads on a search's own dials (m_onSightLinks). */
  void abandonDials( bool keep_on_sight = false );
  /** @brief Off the air nothing is dialed: the read timer stops, unless a read on a search's own dial still has its deadline to meet. */
  void restReadTimer();
  /** @brief Whether link is a search's: any while one runs, and after it the ones it dialed on sight and is still reading. */
  [[nodiscard]] bool isSearchDial( BluetoothLinkInterface* link ) const;
  /**
   * @brief Whether a link that comes ready now can still be the last search's dial on sight.
   *
   * **Whose dial it was decides, not whether the search still runs**: a dial
   * takes seconds, and one made near the end is ready after it. Bounded by
   * bluetoothReadTimeoutMsecs from the end: past it the link is closed,
   * nobody waits for it and an XX would show who we are.
   */
  [[nodiscard]] bool isJustAfterSearch() const;
  /** @brief Ends the dial for the mesh to device_key, failed (no link) or answered by its link. */
  void endMeshDial( const QString& device_key, bool failed );
  /** @brief Queues a dial for the mesh to the neighbour of entry, read already, when SmartBluetoothMeshLinks wants it. */
  void offerMeshDial( const BluetoothBeaconMap::Entry& entry, qint64 now_msecs );
  /** @brief Whether a read just answered on device_key's link is kept as a mesh link. */
  /** @brief SmartBluetoothMeshLinks::wantsNeighbour() by this device's beacon id, unless forceMeshOrder() set the order. */
  [[nodiscard]] bool wantsMeshNeighbour( const SmartBluetoothMeshLinks::Neighbour& neighbour ) const;
  [[nodiscard]] bool keepsReadForMesh( const QByteArray& key, const QString& device_key ) const;
  /** @brief The neighbour of key and device_key, as SmartBluetoothMeshLinks sees it. */
  [[nodiscard]] SmartBluetoothMeshLinks::Neighbour meshNeighbour( const QByteArray& key, const QString& device_key, const QUuid& owner ) const;
  /** @brief Whether a link to device_key (or owner's ready connection) is up or dialed already. */
  [[nodiscard]] bool isLinkedTo( const QString& device_key, const QUuid& owner ) const;
  /** @brief This device's links as SmartBluetoothMeshLinks counts them. */
  [[nodiscard]] SmartBluetoothMeshLinks::Facts meshLinkFacts() const;
  /** @brief Whether link, carrying a connection about to go, stays in the mesh bare: in it, and within bluetoothMeshLinks. */
  [[nodiscard]] bool staysInMesh( BluetoothLinkInterface* link ) const;
  /** @brief GATT links up now, of every kind. */
  [[nodiscard]] int linksUp() const noexcept;
  /** @brief Whether owner's nearness is to be said now, at most three times a bluetoothNearbyLeaseSecs; true notes it said. */
  bool isNearbyReportDue( const QUuid& owner );
  /** @brief Reports owner near, unless done less than a third of a lease ago. */
  void reportNearby( const QUuid& owner, const QByteArray& key, int rssi );
  /** @brief The dialContact() to device_key ended without a link: forgotten, reported by contactDialFailed(). */
  void endContactDial( const QString& device_key );
  /** @brief Always on wanted and not on the air: started again, kept wanted if the start fails. */
  void resumeAlwaysOn();
  /** @brief Gives up every dialContact() not answered yet, each reported by contactDialFailed(). */
  void cancelContactDials();
  /**
   * @brief Closes the link of every connection dialContact() started that got no byte back within bluetoothReadTimeoutMsecs, a dial's own time.
   *
   * **Deliberately the link too, not the connection alone**: an end that
   * answers nothing is most often gone with no word from the stack, and a
   * link kept would take the next start, and what waits, as well.
   */
  void closeUnansweredStarts();
  /** @brief Closes, with a Bye, the links for traffic silent for bluetoothIdleLinkSecs. */
  void closeIdleTrafficLinks();

  [[nodiscard]] qint64 nowMsecs() const;
  /** @brief Records problem for the current search when it tells more than the one kept -- see searchProblem(); an adapter off or gone also ends every link (endAllLinks()). */
  void handleSearchProblem( BluetoothSearchProblem problem );
  /** @brief closeAllLinks(), each connection with a Bye when says_bye; without one for an adapter that can no longer write it. */
  void endAllLinks( bool says_bye );
  /** @brief How much problem tells, higher for more -- searchProblem()'s order; 0 for None. */
  [[nodiscard]] static int telling( BluetoothSearchProblem problem ) noexcept;
  /** @brief Sets lastSearchProblem() to problem, reporting searchProblem() on a change. */
  void setSearchProblem( BluetoothSearchProblem problem );
  /** @brief What not being on the air is called now: no adapter at all, or one switched off. */
  [[nodiscard]] BluetoothSearchProblem offTheAirProblem() const noexcept;
  /** @brief Warns of a start refused the first time only, until one goes through: a retry says its state once. */
  void logRefusalOnce( const QString& refusal );
  /** @brief Writes one mesh frame on link, cut to its MTU, counted; false when the link refused it. */
  bool writeMeshFrame( BluetoothLinkInterface& link, const QByteArray& frame );
  /** @brief Writes transmission's frame on each of its links still up. */
  void transmit( const CompactMeshRouter::Transmission& transmission );
  /** @brief The relay timer fired: what is due leaves. */
  void onRelayTimer();
  /** @brief Arms the relay timer for the router's next relay, or stops it. */
  void armRelayTimer();
  /** @brief link joins the mesh when it is subscribed and either announced or bare (within bluetoothMeshLinks), and not in it already: the store is pushed on it. */
  /** @brief Renews Nearby for every contact a live link is bound to: an accepted link's claim, or the owner read on a link this side dialed. */
  void renewNearbyFromLinks();
  /** @brief When the last accepted link not claimed yet reaches its deadline: no dial before it; 0 for none. */
  [[nodiscard]] qint64 unclaimedLinkDeadlineMsecs() const;
  void joinMesh( BluetoothLinkInterface* link );
  /** @brief Whether this side dialed link: a bare link's role, else its connection's. */
  [[nodiscard]] bool isCentralEnd( BluetoothLinkInterface* link ) const;
  /** @brief Writes this side's presence on a link it keeps for the mesh (CompactLinkPresencePayload): none when the presence names no beacon id or would not fit one frame. */
  void writeLinkPresence( BluetoothLinkInterface& link );
  /** @brief A central's presence on a link this side accepted: the link's claim, recognised as a read presence would be. */
  void handleLinkPresence( BluetoothLinkInterface& link, const QByteArray& envelope );
  /** @brief The accepted link a presence of owner's claims, bare and not failed; nullptr for none. */
  [[nodiscard]] BluetoothLinkInterface* claimedLinkOf( const QUuid& owner ) const;
  /** @brief Whether an accepted link's claim names the beacon map key. */
  [[nodiscard]] bool isClaimed( const QByteArray& key ) const;
  /** @brief Starts a Message handshake on the accepted link a presence of owner's claims; false for none. */
  bool startOnClaimedLink( const QUuid& owner, const QByteArray& static_key );
  /** @brief startOnClaimedLink() for the search under way, unless a connection to owner stands or is being made. */
  void meetOnClaimedLink( const QUuid& owner, const QByteArray& static_key );
  /**
   * @brief The search meets whoever dialed link: a contact by its claim, a stranger by XX.
   *
   * **The central is given bluetoothSearchReadMsecs to say who it is**, from
   * when it listens: a contact always on writes its presence a moment after
   * its subscription, and an XX started before is a stranger's, which it
   * refuses. A stranger's verdict ends the wait at once.
   *
   * **A stranger refused leaves the place, with always-on off**: a
   * peripheral may serve one central at a time, and the next may be the
   * contact looked for.
   * @return True when a connection was started, or waits.
   */
  bool meetOnAcceptedLink( BluetoothLinkInterface& link );
  /** @brief Whether whoever dialed link refused this search already: by its device key, or by the presence it wrote where the stack names no central. */
  [[nodiscard]] bool hasRefusedThisSearch( BluetoothLinkInterface* link ) const;
  /** @brief The bare accepted link's central listens from now, unless it did already. */
  void noteListening( BluetoothLinkInterface& link );
  /** @brief Gives the peripheral what it serves now: m_ownPresence, or m_searchPresence when that is empty and is_searching. */
  void servePresence( bool is_searching );
  /** @brief The search is over, or never began: its presence goes. */
  void dropSearchPresence();
  /** @brief Starts a Message handshake on the link, dialed or accepted, whose last connection proved owner by static_key (m_linkPersons); false for none. */
  bool startOnPersonsLink( const QUuid& owner, const QByteArray& static_key );
  /** @brief linkPersonNearby() for the person of link, at reportNearby()'s pace; nothing while it carries a connection or is out of the mesh. */
  void reportLinkPerson( BluetoothLinkInterface* link );
  /**
   * @brief Starts a Message handshake on a link to device_key kept for the mesh alone (a bare one); false for none.
   *
   * On a link this side dialed it starts as a dial does; on one it accepted
   * it starts as a dialer too, saying who it is and yielding should the other
   * end start at the same time. **Deliberately the one place** a held link
   * becomes a connection for a dial of a contact (dialed_only: the contact's
   * claim covers an accepted one) and for a search meeting a stranger on it.
   * @param contact Whom dialContact() dials: the connection proves their pinned key or nothing (m_contactDialConnections). Null for a search's.
   */
  bool startConnectionOnHeldLink( const QString& device_key, bool dialed_only, const QUuid& contact, const QByteArray& static_key = QByteArray() );
  /**
   * @brief Whether a notification written on link now reaches its other end: always on a link this side dialed; on an accepted one once its central subscribed to the Message pair.
   *
   * The proof is the stack's word (handleMessageSubscribed()) or the mesh
   * pair subscribed: our central asks the mesh pair's subscription after
   * the Message pair's, and GATT keeps their order -- the only proof on
   * Qt's BlueZ peripheral, which reports no descriptor write.
   */
  [[nodiscard]] bool centralListensOnMessagePair( BluetoothLinkInterface* link ) const;
  /** @brief Makes the Message connection startConnectionOnHeldLink() starts on the bare link, and starts its handshake. */
  void startOnBareLink( BluetoothLinkInterface& link, bool is_central, const QUuid& contact, const QByteArray& static_key );
  /** @brief Starts what waits on link for its central's subscription, once it is proven (centralListensOnMessagePair()). */
  void resumePendingStart( BluetoothLinkInterface& link );
  /** @brief Drops link's claim: its beacon id is not believed again until the next rotation. */
  void failClaim( BluetoothLinkInterface* link );
  /** @brief Makes link's connection, wired to this manager; the caller starts the handshake on a link it dialed. */
  /**
   * @brief A Message connection on link, its handshake's gate set: XX answered only while this side searches.
   * @param peer_static_key Given for a contact this side dials: the handshake is IK, sealed to it.
   */
  BluetoothConnection* createConnection( BluetoothLinkInterface& link, bool is_central, bool is_for_traffic, const QByteArray& peer_static_key = QByteArray() );
  /** @brief The bytes per write of a Message connection on link: its MTU's, the configured size at least, never past what one write may carry. */
  [[nodiscard]] int messageChunkSize( const BluetoothLinkInterface& link ) const;
  /** @brief Holds link bare; with awaits_subscription, closed unless in the mesh within bluetoothReadTimeoutMsecs. */
  void keepBare( BluetoothLinkInterface& link, bool is_central, bool awaits_subscription );
  /** @brief A bare link's time to join the mesh ran out: closed, unless it joined. serial tells it from a later link at the same address. */
  void onBareDeadline( BluetoothLinkInterface* link, quint64 serial );
  /** @brief Closes a bare link and forgets it. */
  void closeBare( BluetoothLinkInterface* link );
  /** @brief Closes the bare links this side dialed for a beacon id no longer held: the neighbour has a new one. */
  void closeExpiredMeshLinks();
  /** @brief link leaves the mesh, when it was in it. */
  void dropMeshLink( BluetoothLinkInterface* link );
  /** @brief Adds to MeshStats what the router counted since the last call. */
  void countRouter();
  /** @brief Sets MeshStats' links by kind to what is up now. */
  void publishLinks();

  /** @brief Whether a connection's GATT link is still up when the connection is removed -- see removeConnection(). */
  enum class LinkState
  {
    Open,          /**< The link is closed too (BluetoothLinkInterface::close()), so it does not linger without a connection. */
    KeepInMesh,    /**< As Open, unless the link stays in the mesh (staysInMesh()): then it is kept, bare. */
    AlreadyClosed, /**< The backend reported it gone. */
    RidesSurvivor  /**< A dedup's loser: the link stays, unused, until the link of the peer's other connection goes; closed as Open when there is none. */
  };

  /** @brief Forgets connection, reporting linkDown()/peerDisconnected() as due, and closes its link unless the backend already did. */
  void removeConnection( BluetoothConnection* connection, LinkState link_state = LinkState::Open );

  /** @brief The link of another connection to connection's peer -- the same uuid or the same device -- or null. */
  [[nodiscard]] BluetoothLinkInterface* survivorLinkOf( BluetoothConnection* connection ) const;
  /** @brief A link this side dialed to device_key and holds, other than except; null for an empty key or none. */
  [[nodiscard]] BluetoothLinkInterface* dialedLinkTo( const QString& device_key, const BluetoothLinkInterface* except ) const;
  /** @brief A link device_key dialed to this side (accepted here) that carries something -- a Message connection or the mesh -- other than except; nullptr when none. */
  [[nodiscard]] BluetoothLinkInterface* carryingLinkFrom( const QString& device_key, const BluetoothLinkInterface* except ) const;
  /**
   * @brief The one end of a central link this side no longer needs: it rides the same device's link that carries something, closed otherwise.
   *
   * **Deliberately never closed under such a link where the platform says
   * so** (BluetoothCentralBackendInterface::closingEndsSharedConnection(),
   * Android): there only local GATT clients hold an LE connection, and the
   * last one's disconnect starts the stack's idle timer, which ends the
   * connection a few seconds later with whatever the other side's client
   * carries on it. Elsewhere it closes. A bare link goes through closeBare().
   */
  void releaseCentralLink( BluetoothLinkInterface* link );
  /**
   * @brief Gives up a dial not answered in time -- unless its device talks to us on a link of its own and the backend's disconnect would end that too (closingEndsSharedConnection()).
   *
   * **Deliberately no timer of its own**: ending such a dial by a timer is
   * the very disconnect that ends the talk. Its limit is the life of the
   * link it waits under.
   *
   * Left waiting then, in the backend, which holds one dial per device: it
   * ends by itself, or at the end of the link it waits under
   * (endDialsLeftWaiting()), or with every link (abandonDials()).
   */
  void giveUpDial( const QString& device_key );
  /** @brief The dials left waiting (giveUpDial()) whose device talks to us no more are given up. */
  void endDialsLeftWaiting();
  void handleDialFoundNoService( const QString& device_key );
  /** @brief A silent link device_key holds to this side, nullptr when none: one that speaks is carryingLinkFrom()'s. */
  [[nodiscard]] BluetoothLinkInterface* acceptedLinkFrom( const QString& device_key ) const;
  /**
   * @brief Whether device_key holds a link to this side, silent or not: a dial of ours to it that found no service is held, not hung up.
   *
   * **The silent one too**: a contact that has just dialed says nothing until
   * it has read who we are, and BlueZ's hang-up of our own dial ends every
   * link with that device, a moment later.
   */
  [[nodiscard]] bool holdsItsOwnLink( const QString& device_key ) const;
  /** @brief A link this side dialed came up while its device talks to us on carrier: kept unused under it, whatever it was dialed for. */
  void rideDialUnder( BluetoothLinkInterface& link, BluetoothLinkInterface& carrier );
  /** @brief Starts the connection a link dialed for traffic, or by a search, is for. */
  void startDialedLink( BluetoothLinkInterface& link );
  /** @brief Keeps link open and unused until carrier goes: the two ride one LE connection, and closing link would end carrier's too. */
  void rideLink( BluetoothLinkInterface& link, BluetoothLinkInterface& carrier );
  /** @brief carrier went: the links riding it are closed. */
  void closeRidersOf( BluetoothLinkInterface* carrier );

  /** @brief Mints a link id for connection, now ready and staying, and reports it with linkUp(). */
  void announceLink( BluetoothConnection* connection );

  SecurityManager& m_securityManager;
  const LinkStaticKeyInterface& m_staticKey;
  QUuid m_localPrivateUuid;
  BluetoothPeripheralBackendInterface& m_peripheralBackend;
  BluetoothCentralBackendInterface& m_centralBackend;
  BluetoothConnectionSocketConfig m_connectionConfig;
  NetworkPasswordKeys::MasterKeyDeriver m_masterKeyDeriver{ &NetworkPasswordKeys::deriveMasterKey }; /**< See setMasterKeyDeriverForTesting(). */
  int m_passwordKeysRetryMsecs = 30000; /**< See setPasswordKeysRetryMsecs(). */

  PeripheralObserver* mp_peripheralObserver;
  CentralObserver* mp_centralObserver;

  QList<std::function<void()>> m_airChanges; /**< The changes of the air not run yet, in their order: see changeAir(). */
  bool m_isChangingAir = false; /**< A change of the air is running, perhaps with the event loop turning inside it. */
  bool m_isSearching = false;
  qint64 m_searchEndedMsecs = -1; /**< When the last search ended, on m_clock; -1 before the first end. */
  bool m_dialsHeld = false; /**< dialQueued() holds the dials for an accepted link not claimed yet: logged at the hold and the release. */
  BluetoothSearchProblem m_searchProblem = BluetoothSearchProblem::None;
  QList<BluetoothConnection*> m_connections;
  QHash<BluetoothLinkInterface*, BluetoothConnection*> m_linkToConnection;
  QHash<BluetoothConnection*, bool> m_connectionIsCentral;
  QHash<BluetoothConnection*, quint64> m_linkIds; /**< Every link announced by linkUp() and not yet reported down, with the id minted for it. */

  // The mesh pair
  MeshStats* mp_meshStats = nullptr;
  QHash<BluetoothLinkInterface*, BluetoothMeshFraming> m_meshFramings; /**< What each link's mesh writes put together so far. */
  CompactMeshRouter m_meshRouter;
  CompactMeshRouter::Stats m_routerCounted; /**< The router's stats MeshStats has been given so far. */
  QSet<BluetoothLinkInterface*> m_meshSubscribed; /**< The links whose mesh pair is subscribed. */
  QHash<BluetoothLinkInterface*, int> m_writesLost; /**< Writes the stack lost on each link still up, for its line at close. */
  QHash<BluetoothLinkInterface*, qint64> m_reportedLinks; /**< Every link from handleLinkEstablished() to handleLinkClosed(), whatever it is used for, with when it came up. */
  /** @brief Whom a link's last handshake proved. **Deliberately bare camelCase fields**: a plain data holder. */
  struct LinkPerson
  {
    QUuid uuid;
    QByteArray staticKey;
  };
  /**
   * The links whose other end is known by a handshake, beacon or not: while
   * one stands for the mesh alone, either end starts a connection on it.
   * **A hint, as a claim is**: the next handshake proves the person again.
   * Never saved; gone with the link, at a refusal, at forgetBeaconOwner().
   */
  QHash<BluetoothLinkInterface*, LinkPerson> m_linkPersons;
  int m_chunksOnUnknownLinks = 0; /**< See chunksOnUnknownLinks(). */
  QHash<BluetoothLinkInterface*, int> m_meshLinkIds; /**< The links in the mesh, with the router's id of each. */
  QHash<int, BluetoothLinkInterface*> m_meshLinks; /**< The same, by the router's id. */
  int m_lastMeshLinkId = 0;
  QTimer* mp_relayTimer;
  QHash<QString, QByteArray> m_beaconsLogged; /**< The beacon id last logged for each device key heard. */

  /** @brief A link with no Message connection, not a read. **Deliberately bare camelCase fields**: a plain data holder. */
  struct BareLink
  {
    bool isCentral{ false };
    bool isForTraffic{ false }; /**< Accepted while not searching: its connection, once made, holds back this side's Identity. */
    quint64 serial{ 0 };        /**< Tells it from a later link at the same address, for its deadline. */
    bool hadConnection{ false }; /**< A connection ended on it: what it had on the air may still come. */
    bool holdsDials{ false };   /**< A new accepted link: no dial until it is claimed, at most bluetoothReadTimeoutMsecs after acceptedMsecs. */
    qint64 acceptedMsecs{ 0 };  /**< When the link came up, whatever connections it carried since: its lifetime counts from there. */
    qint64 lastFreshMsecs{ 0 }; /**< An accepted link's last frame the router took as new; acceptedMsecs before any. */
    qint64 listensSinceMsecs{ -1 }; /**< An accepted link's: when its central was first known to listen; -1 before, and after a connection ended on it. */
  };
  QHash<BluetoothLinkInterface*, BareLink> m_bareLinks;
  /** @brief A start on an accepted bare link waiting for its central's subscription to the Message pair. **Deliberately bare camelCase fields**: a plain data holder. */
  struct PendingStart
  {
    QUuid contact; // whom dialContact() dials; null for a search's start
    QByteArray staticKey;
    bool isTimed{ false }; // a search's: the wait for the central's presence is running (meetOnAcceptedLink())
  };
  QHash<BluetoothLinkInterface*, PendingStart> m_pendingStarts; /**< Bare accepted links whose start waits: dropped when the central starts first, at the link's bare deadline, or when it goes. */
  QHash<BluetoothLinkInterface*, QByteArray> m_searchReadLinks; /**< Links a search read a presence on, waiting for Core's verdict, with the beacon map key read. */
  QSet<BluetoothLinkInterface*> m_onSightLinks; /**< Links a search dialed on sight, from their read's start to their connection's: the search's also once it ended. */
  QHash<BluetoothLinkInterface*, QByteArray> m_verdictReadLinks; /**< Links the always-on air read a presence on, held for Core's verdict and a contact's dial, with the beacon map key read. */
  QSet<QByteArray> m_refusedClaims; /**< Beacon ids claimed on accepted links whose central answered this search NotAnswered: not asked again in it. */
  QSet<QString> m_readFirst; /**< Device keys that answered this search NotAnswered: never dialed on sight again in it. */
  /** @brief A device whose dials on sight failed in this search. **Deliberately bare camelCase fields**: a plain data holder. */
  struct FailedOnSight
  {
    int failures = 0; // in a row: each doubles the pause, as a failed read's (BluetoothBeaconMap::retryPauseMsecs())
    qint64 notBeforeMsecs = 0;
  };
  QHash<QString, FailedOnSight> m_failedOnSight; /**< By device key, for this search alone. */
  QSet<QString> m_leftToTheirDial; /**< Device keys that answered this search's dial with no BeeBEEP service on BlueZ: not dialed on sight again in it, they dial us. */
  QSet<QString> m_dialsLeftWaiting; /**< Device keys whose dial was not given up, their device talking on its own link: see giveUpDial(). */
  QSet<BluetoothLinkInterface*> m_waitingForTheirs; /**< Links this side dialed, up while their device holds a silent link to us: started if it stays silent. */
  QSet<BluetoothLinkInterface*> m_messageSubscribed; /**< Accepted links whose central the stack said subscribed to the Message pair. */
  quint64 m_lastBareSerial = 0;
  int m_forcedMeshOrder = 0; /**< forceMeshOrder(): -1 below, 1 above, 0 by the beacon ids. */
  QHash<BluetoothLinkInterface*, BluetoothLinkInterface*> m_riders; /**< Links kept open and unused, never a connection, with the link whose LE connection they share (rideLink()). */
  QHash<BluetoothLinkInterface*, QByteArray> m_linkKeys; /**< The links this side dialed, with the beacon map key of what they were dialed to, when known. */
  QByteArray m_ownBeaconId;
  QByteArray m_ownPresence; /**< What the presence characteristic serves, written on the links this side keeps for the mesh too. */
  QByteArray m_searchPresence; /**< What it serves while a search runs and m_ownPresence is empty; gone with the search, never written on a link. */
  QByteArray m_servedPresence; /**< What the peripheral was last given. */
  /** @brief What a central's presence on an accepted link says: a hint of whose the link may be, never proof. **Deliberately bare camelCase fields**: a plain data holder. */
  struct LinkClaim
  {
    QByteArray key;            /**< The beacon id inside the presence. */
    QUuid owner;               /**< The contact it was recognised as; null until then, or for a stranger's. */
    QByteArray ownerStaticKey; /**< The owner's pinned static key, for a search's IK start on the link. */
    bool isStranger{ false };  /**< Core's verdict came: nobody of ours. */
  };
  QHash<BluetoothLinkInterface*, LinkClaim> m_linkClaims; /**< Accepted links whose central wrote its presence. */
  QHash<QByteArray, qint64> m_failedClaims; /**< Beacon ids whose claim a handshake disproved, until when they are not believed again. */
  QHash<BluetoothConnection*, BluetoothLinkInterface*> m_claimConnections; /**< Connections this side started on a claimed link, not proved yet. */
  QHash<BluetoothConnection*, QUuid> m_contactDialConnections; /**< Connections a dialContact() started, a claimed link's included, with whom it dials: the contact's pinned key decides (recognitionRequested()), never a search's judge. */
  SmartBluetoothReadQueue m_meshDialQueue; /**< The dials for the mesh, by the read queue's rules within bluetoothMeshLinks. */
  QHash<QString, QByteArray> m_meshDialsByDevice; /**< Dials for the mesh not answered: device key to beacon map key. */

  // The always-on air
  MeshConfig m_meshConfig;
  bool m_isAlwaysOn = false;
  bool m_isAlwaysOnWaiting = false; /**< Always on is wanted but not on the air: the adapter off, or its start refused. */
  bool m_isAdapterPowered = true; /**< Until BluetoothAdapterWatch says otherwise. */
  bool m_isAdapterAbsent = false; /**< No adapter on this machine: why it is not powered. */
  QSet<QString> m_refusalsLogged; /**< What a retry would say again: each once, until a start goes through. */
  bool m_isPowerSaving = false;
  bool m_isScanListening = false;
  QElapsedTimer m_clock;
  qint64 m_lastTrafficMsecs = -1;
  QTimer* mp_scanTimer;
  QTimer* mp_readTimer;
  QTimer* mp_passwordKeysRetryTimer; /**< Single-shot: always-on short of memory for the seal tries again (setAlwaysOn()). */
  BluetoothBeaconMap m_beaconMap;
  SmartBluetoothReadQueue m_readQueue;
  QHash<QString, QByteArray> m_readsByDevice; /**< Reads dialed and not ended: device key to beacon map key. */
  QHash<BluetoothLinkInterface*, QString> m_readLinks; /**< The links of those reads, once established, to their device key. */
  QHash<QUuid, qint64> m_nearbyReportedMsecs; /**< When nearbyHeard() last reported each contact. */

  /** @brief A dialContact() out. **Deliberately bare camelCase fields**: a plain data holder. */
  struct ContactDial
  {
    QUuid owner;
    qint64 deadlineMsecs{ 0 };
    QByteArray staticKey; // their pinned key, for an IK handshake once the link is up
  };
  bool m_answersStrangers{ false }; /**< See setAnswersStrangers(). */
  BluetoothHelloStampGuard m_helloStamps; /**< See setAnswerableKeys(). */
  AnnounceCounter m_helloStampCounter{ 0, 0 }; /**< See setHelloStampCounter(). */
  QHash<QString, ContactDial> m_contactDials; /**< By device key. */
  QHash<BluetoothConnection*, qint64> m_unansweredStarts; /**< Connections a dialContact() started on a kept link, with when: until the first byte back (closeUnansweredStarts()). */
  QHash<BluetoothConnection*, qint64> m_trafficLinks; /**< Links no search opened, and a search's once it ended, with when they last carried a Message. */
};

#endif // MM_BLUETOOTHMANAGER_H
