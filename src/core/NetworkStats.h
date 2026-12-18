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


#ifndef MM_NETWORKSTATS_H
#define MM_NETWORKSTATS_H

#include "DialOutcome.h"
#include "DialReason.h"
#include "Message.h"
#include "NetworkStatsSnapshot.h"
#include "PeerCheckProtocol.h"
#include "SmartSendClass.h"
#include "SmartUnicastAnnounce.h"

#include <QElapsedTimer>

#include <array>
#include <atomic>
#include <optional>

/**
 * @class NetworkStats
 * @brief Lock-free counters of what BeeBEEP's network actually costs: bytes and frames per Message::Type, connections, dials, handshakes, event-loop lateness.
 *
 * Read out by the console's own `network_stats` command and by the
 * scaling measurements. It only ever counts: nothing here decides
 * anything, so switching the counting off would change no behavior --
 * which is why there is no switch.
 *
 * **Shared across threads without moving, like SecurityManager**: every
 * counter is a `std::atomic`, written by whichever thread does the work
 * (the network thread for traffic and dials, Core's for its own tick) and
 * read by whichever asks. Nothing is owned, nothing is a QObject, there is
 * no signal: a reader calls snapshot() whenever it wants a number.
 *
 * **Relaxed memory ordering throughout**: these counters order nothing and
 * guard nothing -- no other memory becomes visible because a counter was
 * seen. `memory_order_relaxed` is the correct ordering for a pure
 * statistic, and it keeps the cost on ConnectionSocket's own send/receive
 * path down to a single uncontended atomic add.
 *
 * **Deliberately not per connection or per peer**: the question is what
 * one workstation costs in total at a given N, and a per-connection
 * breakdown of 20000 connections is a memory cost of its own. A single
 * set of process-wide counters answers the question and cannot itself
 * become the scaling problem it was built to measure.
 */
class NetworkStats
{
public:
  NetworkStats();

  NetworkStats( const NetworkStats& ) = delete;
  NetworkStats& operator=( const NetworkStats& ) = delete;
  NetworkStats( NetworkStats&& ) = delete;
  NetworkStats& operator=( NetworkStats&& ) = delete;

  // Traffic

  /**
   * @brief Counts one frame of message_type written to a peer.
   * @param message_type The type of the Message that frame carries; anything outside [0, NumMessageTypes) is ignored.
   * @param wire_bytes What the frame occupied on the socket, length prefix included.
   */
  void countMessageSent( Message::Type message_type, qint64 wire_bytes ) noexcept;

  /**
   * @brief Counts one frame of message_type successfully decoded from a peer.
   * @param message_type The decoded Message's own type; anything outside [0, NumMessageTypes) is ignored.
   * @param wire_bytes What the frame occupied on the socket, length prefix included.
   */
  void countMessageReceived( Message::Type message_type, qint64 wire_bytes ) noexcept;

  /**
   * @brief Counts one complete frame that could not be decoded into a Message at all.
   * @param wire_bytes What the frame occupied on the socket, length prefix included.
   */
  void countUndecodableFrame( qint64 wire_bytes ) noexcept;

  /**
   * @brief Counts one frame dropped because its version is below Message's oldest readable one -- also counted by countUndecodableFrame().
   *
   * **Deliberately its own counter**: a development build from before the
   * "fields only grow" rule, or a tamperer rewriting version bytes on an
   * unencrypted link -- neither closes the connection any longer
   * (DecodeError::VersionBelowFloor), so this is where it shows.
   */
  void countFrameBelowOldestVersion() noexcept;

  // The links' send queues (LinkSendQueue)

  /**
   * @brief Moves the send-queue gauges of send_class by the deltas: + when a frame is queued, - when it is handed to the socket or dropped.
   *
   * **Gauges summed over every link**, never reset by reset(): they say
   * what waits right now. link_queued_bytes is the queuing link's own depth
   * of that class after the change, folded into the class's peak.
   */
  void countSendQueueChange( SmartSendClass::Class send_class, qint64 frames_delta, qint64 bytes_delta, qint64 link_queued_bytes ) noexcept;
  /** @brief Counts frames of send_class handed from a link's queue to its socket, and their bytes. */
  void countSendQueueWritten( SmartSendClass::Class send_class, qint64 wire_bytes ) noexcept;
  /** @brief Counts frames dropped from a link's queues because the link closed (LinkSendQueue::clear()). */
  void countSendQueueDropped( qint64 frames ) noexcept;

  // Connections and dials

  /**
   * @brief One outbound connection attempt just started: it is now both attempted and in progress.
   * @param reason What asked for it; a value outside [0, NumDialReasons) is counted as attempted but under no reason.
   */
  void noteDialStarted( DialReason reason ) noexcept;

  /**
   * @brief One outbound attempt settled: it leaves "in progress", and counts as failed unless it got as far as a handshake.
   * @param outcome How it ended (classifyDialEnd()); std::nullopt for a dial we ended ourselves, which counts as failed under no outcome.
   */
  void noteDialFinished( std::optional<DialOutcome> outcome ) noexcept;

  /** @brief One dial request the budget did not let through at once. */
  void noteDialDeferred() noexcept;

  /** @brief One dial request dropped because a connection to that address already exists. */
  void noteDialRequestDroppedAlreadyConnected() noexcept;

  /** @brief One failed dial queued again for a retry. */
  void noteDialRetryScheduled() noexcept;

  /** @brief One retry found no longer worth dialing at its turn. */
  void noteDialRetryDroppedAtRecheck() noexcept;

  /** @brief One retry actually dialed. */
  void noteDialRetryDialed() noexcept;

  /** @brief One re-check at dequeue postponed its entry (the address only half taken). */
  void noteDialRecheckPostponed() noexcept;

  /**
   * @brief Tells the counters how deep the dial queue is now, keeping the deepest seen.
   * @param depth Entries waiting in the queue.
   */
  void noteDialQueueDepth( qint64 depth ) noexcept;

  /**
   * @brief Publishes SmartDialer's own two gauges, so a scripted check can hold them against dialsInProgress.
   * @param in_flight Dials the dialer let through and that have not ended.
   * @param queue_depth Requests waiting in its queue.
   */
  void noteDialerState( qint64 in_flight, qint64 queue_depth ) noexcept;

  /** @brief Publishes how many prefixes the dialer's memory holds as Good and as Filtered. */
  void notePrefixState( qint64 good, qint64 filtered ) noexcept;

  /** @brief A message to the room of whoever is online now was refused: too many people online in it. */
  void noteDefaultChatSendRefused() noexcept;

  /** @brief Copies of the room's messages turned "not delivered": still unacknowledged at their deadline. */
  void noteDefaultChatCopiesFailed( int copies ) noexcept;

  /** @brief A message to the room dropped on arrival, unacknowledged: its sender was over the pace. */
  void noteDefaultChatPaceDropped() noexcept;

  /** @brief A non-contact's message, edit, deletion or poll change in a private chat dropped on arrival, unacknowledged: over its pace. */
  void noteStrangerChatAckedDropped() noexcept;

  /** @brief A non-contact's typing, reaction, read or read request in a private chat dropped on arrival: over its pace. */
  void noteStrangerChatBestEffortDropped() noexcept;

  /** @brief A received message refused, unacknowledged: its uuid names a row of another sender or another chat. */
  void noteChatMessageUuidTaken() noexcept;

  /** @brief Silence judging (SmartSilenceJudge): witnesses pinged, in either round. */
  void noteWitnessPingsSent( int pings ) noexcept;

  /** @brief Silence judging: a silent peer judged "X, or the path to X" from a read already there -- no witness asked. */
  void noteSilenceVerdictByEvidence() noexcept;

  /** @brief Silence judging: a silent peer judged "X" after asking witnesses, or with nobody to ask. */
  void noteSilenceVerdictPeer() noexcept;

  /** @brief Silence judging: a silent peer judged "me": our own side of the interface. */
  void noteSilenceVerdictMe() noexcept;

  /** @brief Silence judging: an interface left "connection problems" because a byte was read on it. */
  void noteConnectionProblemsCleared() noexcept;

  /** @brief Silence judging: open judgments dropped by a late network tick, instead of condemning everybody at once. */
  void noteJudgmentsForgivenByLateTick( int judgments ) noexcept;

  /** @brief Silence judging: gauge, the interfaces in "connection problems" right now. */
  void noteConnectionProblemsInterfaces( qint64 interfaces ) noexcept;

  /** @brief PeerCheck: a suspect confirmed by the second Ping's silence -- we are sure enough to tell the group. */
  void notePeerCheckConfirmed() noexcept;

  /** @brief PeerCheck: messages sent (**deliberately not through SmartOutbox**, so counted here). */
  void notePeerChecksSent( int messages ) noexcept;
  /** @brief A download with a live link and no chunk for its wait asked its sender again. */
  void noteFileTransferStallAsked() noexcept;

  /** @brief A download asked again fileTransferStallAsksMax times with no chunk in between, and stopped asking. */
  void noteFileTransferStallGivenUp() noexcept;

  /** @brief A file chunk from a peer other than the download's own sender, dropped unwritten. */
  void noteFileChunkFromAnotherPeer() noexcept;

  /** @brief A file chunk outside the size its offer declared, which failed its download. */
  void noteFileChunkOutOfBounds() noexcept;

  /** @brief PeerCheck: a message received, whatever became of it. */
  void notePeerCheckReceived() noexcept;

  /** @brief PeerCheck: a received hint that sent our own Ping to its suspect. */
  void notePeerCheckActedOn() noexcept;

  /** @brief Key pinning: a direct link's handshake proved the key now pinned for its user (a first pin, the same key, or an accepted change). */
  void noteLinkProven() noexcept;

  /** @brief Key pinning: a direct link's handshake proved a key other than the one pinned -- rejected, accepted automatically or waiting for the user alike. */
  void noteLinkKeyMismatch() noexcept;

  /** @brief Compatibility: a message of a type this build does not know arrived, direct or relayed -- every one, not only the first per peer. */
  void noteUnknownTypeReceived() noexcept;

  /** @brief Relay: a Relay envelope addressed here held, still sealed, because its origin's E2E key was not here yet. */
  void noteRelayEnvelopeHeld() noexcept;

  /** @brief Relay: a held Relay envelope opened once its origin's key was pinned. */
  void noteRelayEnvelopeReleased() noexcept;

  /** @brief Relay: a held Relay envelope dropped: its origin's key did not come in time, or a bound made room (the eviction counts here too). */
  void noteRelayEnvelopeExpired() noexcept;

  /** @brief A sealed Relay envelope opened here and refused by its replay counter: 0, taken already, or older than the window (RelayReplayWindow). */
  void noteRelayEnvelopeReplayedByCounter() noexcept;

  /** @brief Relay: an envelope this node originated left in clear carrying its own identity card -- the key bootstrap, which no seal can carry. */
  void noteRelayEnvelopeSentPlainOwnCard() noexcept;

  /** @brief Relay: an envelope in clear dropped here, addressed here or to forward, because it wraps anything but its origin's own identity card. */
  void noteRelayEnvelopePlainRefused() noexcept;

  /** @brief Plugins: a PluginData decoded and handed to the plugin host. */
  void notePluginDataReceived() noexcept;

  /** @brief Plugins: a PluginData dropped -- an unknown kind, a malformed payload, or one the host refused (no such session, a non-participant). The connection stays open. */
  void notePluginDataDropped() noexcept;

  /** @brief Plugins: a PluginData whose sequence the session had already received from that sender -- dropped, acked again. */
  void notePluginDataDuplicate() noexcept;

  /** @brief Plugins: a DeliveryClass::Bounded message that reached its deadline unacked -- the session was told. */
  void notePluginDeliveryFailed() noexcept;

  /** @brief Plugins: a PluginData for a session this side has but is not running (waiting for its Start, or Suspended) -- neither delivered nor acked, the sender comes again. */
  void notePluginDataHeld() noexcept;

  /** @brief Plugins: an external plugin's app launched for a session. */
  void notePluginBridgeLaunch() noexcept;

  /** @brief Plugins: an external plugin's app that could not be launched, or the bridge could not listen for it. */
  void notePluginBridgeLaunchFailed() noexcept;

  /** @brief Plugins: a connection to the plugin bridge authenticated by its launch's token. */
  void notePluginBridgeConnection() noexcept;

  /** @brief Plugins: a connection to the plugin bridge closed before or at its auth: a wrong, expired or used token, another command first, too many waiting, too slow. */
  void notePluginBridgeAuthFailed() noexcept;

  /** @brief Plugins: a bridge command refused by the guard: another session's id, or a participant outside the session. */
  void notePluginBridgeCommandRefused() noexcept;

  /** @brief Plugins: a bridge event dropped because its line would exceed [Plugins] bridgeMaxLineBytes. */
  void notePluginBridgeOversize() noexcept;

  /** @brief Plugins: a datum dropped, never acked, from a session's held backlog over [Plugins] bridgeBacklogMax (the oldest goes). */
  void notePluginBridgeBacklogDropped() noexcept;

  /** @brief Counts a mini-app bundle file served. */
  void noteMiniAppPagesServed() noexcept;

  /** @brief Counts a mini-app request refused. */
  void noteMiniAppRequestsRefused() noexcept;

  /** @brief Counts a mini-app WebSocket upgrade refused. */
  void noteMiniAppUpgradesRefused() noexcept;

  /** @brief Counts a mini-app page resumed. */
  void noteMiniAppResumes() noexcept;

  /** @brief Plugins: an invitation to a plugin session sent (one per invitee). */
  void notePluginInviteSent() noexcept;

  /** @brief Plugins: an invitation to a plugin session received and taken (shown, or answered busy/unavailable by this side). */
  void notePluginInviteReceived() noexcept;

  /** @brief Plugins: an invitation dropped silently -- over `[Plugins] maxPendingInvitesFromContact` from that contact for that plugin. */
  void notePluginInviteDropped() noexcept;

  /** @brief Plugins: a non-contact's invitation whose line was written already read, another one from that person notified within `[Plugins] nonContactAttemptLineSecs`. */
  void notePluginNonContactAttemptQuiet() noexcept;

  /** @brief Plugins: an invitation answered unavailable with nothing shown -- its plugin is not here and its category, or every plugin, is disabled by the rc policy. */
  void notePluginInviteSuppressed() noexcept;

  /** @brief Plugins, LiveChannel: a frame sent as a UDP datagram. */
  void noteLiveChannelSent() noexcept;

  /** @brief Plugins, LiveChannel: a frame sent on the TCP fallback (Message::Type::LiveChannelFrame, a direct link only). */
  void noteLiveChannelFallbackSent() noexcept;

  /** @brief Plugins, LiveChannel: a frame not sent: no path to that participant (no UDP proof and no direct link -- there is no relayed channel yet). */
  void noteLiveChannelNotSent() noexcept;

  /** @brief Plugins, LiveChannel: a frame received as a UDP datagram, opened and fresh. */
  void noteLiveChannelReceived() noexcept;

  /** @brief Plugins, LiveChannel: a frame received on the TCP fallback, opened and fresh. */
  void noteLiveChannelFallbackReceived() noexcept;

  /** @brief Plugins, LiveChannel: a frame opened below its stream's highest sequence, inside the replay window: delivered. */
  void noteLiveChannelOutOfOrder() noexcept;

  /** @brief Plugins, LiveChannel: a frame opened that its stream's window had already seen (a replay, or the other path's copy): dropped. */
  void noteLiveChannelReplayed() noexcept;

  /** @brief Plugins, LiveChannel: a frame opened but older than its stream's replay window: dropped. */
  void noteLiveChannelDroppedLate() noexcept;

  /** @brief Plugins, LiveChannel: a frame whose AES-256-GCM seal did not open (tampered, another key): dropped silently. */
  void noteLiveChannelAuthFailed() noexcept;

  /** @brief Plugins, LiveChannel: a datagram or fallback frame refused before any crypto -- another magic or format, bad flags, an unknown token: dropped silently. */
  void noteLiveChannelUnframed() noexcept;

  /** @brief Key pinning: a signing key pinned for a peer -- the first one, or one replacing the pinned one under the same E2E key. */
  void noteSigningKeyPinned() noexcept;

  /** @brief Key pinning: a signing key whose binding did not verify over a link proving the pinned E2E key, dropped. */
  void noteSigningKeyRejected() noexcept;

  /** @brief Identity cards: a card whose keys were pinned for a uuid that had none -- introduced by the snapshot's signer. */
  void noteIdentityCardIntroduced() noexcept;

  /** @brief Identity cards: a card carrying a key other than a pinned one, discarded (never a rename, never a re-pin). */
  void noteIdentityCardDiscarded() noexcept;

  /** @brief Identity cards: a card malformed or failing its own signature, dropped. */
  void noteIdentityCardRejected() noexcept;

  /** @brief A gossip report (an entry, a card a third peer handed over) of another key than a pin, discarded: gossip gives a first key, never another one. */
  void notePinKeptAgainstGossip() noexcept;

  /** @brief Link limits: a link refused past this node's total of identified links. */
  void noteLinkRefusedOverTotal() noexcept;

  /** @brief Link limits: a link refused past its user's ceiling of links not proving the pinned key. */
  void noteLinkRefusedOverOtherKeyCeiling() noexcept;

  /** @brief Link limits: a link refused because its host brought more new identities than its pace. */
  void noteNewIdentityRefused() noexcept;

  /** @brief A send to a person whose every live link proves another key than the pin, withheld. */
  void noteSendWithheldFromAnotherKey() noexcept;

  /** @brief A 5.x dial withheld: a network password set, the address learned from a 5.x datagram, a Bonjour record or a silent native dial. */
  void noteLegacyDialWithheld() noexcept;

  /** @brief The old `BEE-BEEP` sent again at its period (a start's or a search's not counted). */
  void noteLegacyBeepRepeated() noexcept;

  /** @brief One `BEE-BEEP` sent by unicast: to a host to contact, or in a search's runs. */
  void noteLegacyBeepUnicastSent() noexcept;

  /** @brief A 5.x dialed us under another network password and was refused. */
  void noteLegacyInboundRefusedForPassword() noexcept;

  /** @brief Identity cards: a request sent to the peer whose gossip named people known here only by gossip. */
  void noteIdentityCardRequestSent() noexcept;

  /** @brief Identity cards: a card handed over in answer to a peer's request. */
  void noteIdentityCardSent() noexcept;

  /** @brief Identity cards: a card received in answer to our own request, handed on to be judged. */
  void noteIdentityCardReceived() noexcept;

  /** @brief Identity cards: a card in an answer that no request of ours to that peer asked for, dropped. */
  void noteIdentityCardUnasked() noexcept;

  /** @brief A row made from a card, never met and named by nothing, erased after its active days. */
  void noteUnmetCardRowSwept() noexcept;

  /** @brief A verified identity card, or a sealed envelope opening with a gossiped key, that made no row: its neighbour had already made as many as it may, or its person is out of sight of our circles. */
  void noteCardRowRefused() noexcept;

  /** @brief Someone known only by gossip forgotten because the table of them was full. */
  void noteGossipHintEvicted() noexcept;
  /** @brief Our whole peer list was longer than GossipPayload::c_maxEntries: the answer left with the first of them, not as a full list. */
  void notePeerListAnswerCut() noexcept;
  /** @brief A link closed because what waited for it passed linkQueueMaxBytes: a peer that does not read. */
  void noteSendQueueOverflow() noexcept;

  /** @brief A second report of another E2E key for someone known only by gossip: the first is kept. */
  void noteGossipHintKeyDisagreement() noexcept;

  /** @brief A peer-list gossip, digest or request that arrived through a relay, dropped: each travels only over a direct link. */
  void noteRelayedPeerListMessageDropped() noexcept;

  /** @brief Identity: a UserIdentityRequest sent through a relay, a sealed envelope having carried a newer profile version than the one held. */
  void noteIdentityRequestThroughRelay() noexcept;

  /** @brief Groups: a snapshot received with at least one newer aspect whose signature verified. */
  void noteGroupSnapshotSigned() noexcept;

  /** @brief Groups: a snapshot with at least one newer aspect nobody spoke for -- unsigned from a peer that signs, or a signature that does not verify. */
  void noteGroupSnapshotRefused() noexcept;

  /** @brief Groups: a GroupDigest posted to a peer at connect, in place of one snapshot per shared group. */
  void noteGroupDigestSent() noexcept;

  /** @brief Groups: a GroupRequest posted, naming the groups whose digest differed or that we do not hold. */
  void noteGroupRequestSent() noexcept;

  /** @brief Groups: a snapshot posted in answer to a GroupRequest. */
  void noteGroupSnapshotAnswered() noexcept;

  /** @brief Groups: an acceptance of one of our invitations completed: the invitee added. */
  void noteGroupInvitationAccepted() noexcept;

  /** @brief Groups: a decline of one of our invitations. */
  void noteGroupInvitationDeclined() noexcept;

  /** @brief Groups: an acceptance whose signature or card did not verify -- the invitation stays pending. */
  void noteGroupAcceptanceRefused() noexcept;

  /** @brief An invitation from someone not our Contact, dropped by `Privacy/DropGroupInvitationsFromNonContacts`. */
  void noteGroupInvitationDropped() noexcept;

  /** @brief Groups: a snapshot of a group we do not hold, or left, naming us with no acceptance of ours to let it in. */
  void noteGroupAdoptionRefused() noexcept;

  /** @brief Lease: Announces this node sent (the burst, renewals, immediate ones). */
  void noteAnnounceSent() noexcept;

  /** @brief Lease: Byes this node sent, repeats included. */
  void noteByeSent() noexcept;

  /** @brief Lease: our last Announce sent in unicast to a newcomer. */
  void noteBootstrapAnswerSent() noexcept;

  /** @brief Discovery: a unicast datagram (an answer, a first-contact Announce) the socket tried and wrote less than whole -- a full send buffer, never tried again. */
  void noteUnicastWriteLost() noexcept;

  /** @brief Lease: Announces that passed every check on the network thread. */
  void noteAnnounceHeard() noexcept;

  /** @brief Lease: Announces and Byes whose counter was not above the last one accepted from that pair, or a Bye from nobody heard -- repeats and replays, dropped without a verify. */
  void noteAnnounceStale() noexcept;

  /** @brief Lease: Announces and Byes whose signature did not verify, or that found this tick's verify budget spent. */
  void noteAnnounceRejected() noexcept;

  /** @brief First contact: one unicast Announce a run of kind sent (SmartUnicastAnnounce). */
  void noteUnicastAnnounceSent( SmartUnicastAnnounce::Kind kind ) noexcept;

  /** @brief First contact: an accepted Announce came from an address a run announced to in this round, counted once per address and round. */
  void noteUnicastAnnounceAnswered() noexcept;
  /** @brief A renewal of a pair our dials never reached was answered by unicast (SmartUnreachedAnswer). */
  void noteUnreachedAnswerSent() noexcept;

  /** @brief First contact: a saved address not dialed at a start, its peer linked or heard during the wait. */
  void noteKnownAddressDialSkipped() noexcept;

  /** @brief `[HostsFile] AcceptOnlyFromListed`: a discovery datagram from an address off the administrator's list, dropped unread. */
  void noteNotListedDatagramDropped() noexcept;

  /** @brief `[HostsFile] AcceptOnlyFromListed`: a link with an address off the administrator's list refused, inbound or a dial. */
  void noteNotListedLinkRefused() noexcept;

  /** @brief A discovery dial not followed: the address is outside every network we joined and answered no unicast Announce of ours. */
  void noteDiscoveryDialOffLinkDropped() noexcept;

  /** @brief A discovery dial toward an identity not yet known refused by the newcomer budget (SmartNewcomerDials). */
  void noteNewcomerDialRefused() noexcept;

  /** @brief An inbound Hello that did not open under the network password (SmartHelloRefusals counts it per host). */
  void noteHelloRefused() noexcept;

  /** @brief A host reached the warning count of Hellos that do not open in its window: its one warning was logged. */
  void noteHelloRefusalWarning() noexcept;

  /** @brief A refusal held back before it was sent, to a host that insists. */
  void noteHelloRefusalHeld() noexcept;

  /** @brief Lease: Byes that verified. */
  void noteByeHeard() noexcept;

  /** @brief Lease: discovery datagrams that did not unframe or decode -- another group's password, another version, garbage. */
  void noteDiscoveryDatagramDropped() noexcept;

  /** @brief Lease: of those, the ones of a BeeBEEP under another network password -- a seal that does not open, or the form our key does not take (DiscoveryDatagramRefusal), on any network. */
  void noteDiscoveryDatagramOfOtherPassword() noexcept;

  /** @brief Circles: Announces Core heard from an installation out of sight -- no claim taken, the pair's own claim ended. */
  void noteAnnounceOutOfSight() noexcept;

  /** @brief Circles: a dial not made because its peer is out of sight by what it last declared -- an Announce's, a saved address's, a gossip entry's, a queue's. */
  void noteDialWithheldOutOfSight() noexcept;

  /** @brief Circles: Core closed every link to a peer out of sight (a Bye OutOfSight) -- once per peer, however many links it had. */
  void notePeerClosedOutOfSight() noexcept;

  /** @brief Circles: Core closed every link to a peer that declared no circles in time (a Bye SightNotDeclared) -- once per peer. */
  void notePeerClosedSightNotDeclared() noexcept;

  /** @brief Circles: a held peer closed for the circles hold's room -- its count, its bytes, or the largest when the total was reached; counted in peersClosedSightNotDeclared too. */
  void noteCirclesHoldOverflow() noexcept;

  /** @brief Circles: a link ended on the peer's Bye saying we are out of its sight. */
  void noteLinkClosedByPeerOutOfSight() noexcept;

  /** @brief Circles: count undelivered copies of our group messages withdrawn because their member is out of sight. */
  void noteGroupCopiesWithdrawnOutOfSight( int copies ) noexcept;

  /** @brief Circles: a BeeBEEP 5 peer our circles do not accept, refused at its HELLO or closed when our circles changed. */
  void noteLegacyPeerRefusedOutOfSight() noexcept;

  /** @brief Circles: a dial to a BeeBEEP 5 peer it aborted right after our HELLO, sharing none of our circles by what it last declared -- out of its sight, not a failure. */
  void noteLegacyHandshakeEndedOutOfSight() noexcept;

  /** @brief Lease: a uuid lost its last claim in the lease table. */
  void noteLeaseExpired() noexcept;

  /** @brief Profile sync: a connect-time request not sent -- the peer's Announce says its version equals ours. */
  void noteConnectRequestSkipped() noexcept;

  /** @brief Profile sync: a request sent because a linked peer announced a newer profile or avatar version. */
  void noteAnnouncedVersionRequest() noexcept;

  /** @brief Gossip: an event about a peer not sent to a recipient heard on that peer's interface (SmartGossipAudience). */
  void noteGossipEventWithheld() noexcept;

  /** @brief Gossip: a PeerListRequest sent because a peer heard first-hand is reached by no link and no route (SmartHeardUnreached). */
  void notePeerListRequestForUnreached() noexcept;

  /** @brief Keepalive: a link probed because its peer's Broadcast claim expired while the link was up (ConnectionSocket::probeOnSilence()). */
  void noteProbeOnSilence() noexcept;

  /** @brief Gauge: the peers kept to be dialed when our circles bring them into sight (OutOfSightRedials), set by Core at each change. Survives a reset. */
  void setOutOfSightRedialsKept( qint64 kept ) noexcept;

  /** @brief Lease: publishes the announcement period last chosen and the N_local it was chosen from (gauges). */
  void noteAnnounceSchedule( qint64 period_msecs, qint64 heard_peers ) noexcept;

  /** @brief PeerCheck: a received hint that led to no probe, and why. */
  void notePeerCheckIgnored( PeerCheckProtocol::IgnoreReason reason ) noexcept;

  /**
   * @brief Publishes this tick's keepalive schedule, gauges network_stats reports.
   * @param native_connections The handshaked native connections it was computed from.
   * @param interval_msecs The caller's threshold, the keepalive interval.
   * @param callee_idle_msecs The callee's threshold.
   * @param idle_dead_msecs The stretched idle dead time.
   */
  void noteKeepaliveSchedule( qint64 native_connections, qint64 interval_msecs, qint64 callee_idle_msecs, qint64 idle_dead_msecs ) noexcept;

  /** @brief Publishes how many links run slower than our own schedule because the peer's Pong said so, and the slowest such pace. */
  void noteKeepaliveAdoption( qint64 adopted_links, qint64 largest_adopted_msecs ) noexcept;

  /** @brief Keepalive: publishes how many links idle at the heard pace this tick (a peer heard in broadcast, and the heard pace slower than the formula). */
  void noteKeepaliveHeardPaceLinks( qint64 heard_pace_links ) noexcept;

  /** @brief One inbound TCP connection was accepted, before anything is known about who dialed. */
  void noteInboundAccepted() noexcept;

  /** @brief One connection completed its handshake: a new established connection, and one more handshake overall. */
  void noteHandshakeCompleted() noexcept;

  /** @brief One connection that had completed its handshake is gone. */
  void noteEstablishedConnectionClosed() noexcept;

  // Event loop health

  /**
   * @brief Tells the lateness counters how long a heartbeat tick is nominally supposed to take.
   *
   * **The nominal interval lives here, not in the two callers**: Core and
   * NetworkManager both receive TickManager's heartbeat without knowing
   * what interval it was built with, and a constant copied into each of
   * them would silently lie the day a test (or a future power-saving mode)
   * changes it. They report the gap they measured; this class alone turns a
   * gap into a lateness. Default 1000 ms, TickManager's own default.
   *
   * @param interval_msecs What TickManager was constructed with; a value below 1 is ignored.
   */
  void setTickIntervalMsecs( int interval_msecs ) noexcept;

  /**
   * @brief Records the gap between two consecutive heartbeat ticks on Core's own thread, keeping the worst lateness seen.
   *
   * **A gap, not a lateness**: everything above the nominal interval is a
   * tick that could not be served on time -- an event loop busy elsewhere,
   * which is exactly an "event-loop stall". A gap at or below the
   * interval records nothing.
   *
   * @param gap_msecs Milliseconds since the previous tick on that thread.
   */
  void noteCoreTickGap( qint64 gap_msecs ) noexcept;

  /** @brief The network thread's own counterpart to noteCoreTickGap(). */
  void noteNetworkTickGap( qint64 gap_msecs ) noexcept;

  /**
   * @brief The main thread has left GuiStallWatchdog's probe unanswered for overdue_msecs so far: the gauge of the stall under way.
   *
   * **A gauge beside the counters**: once Core no longer shares the main
   * thread, a console can ask in the middle of a stall how long it has
   * lasted; the counters only learn of it at its end.
   */
  void noteGuiStallOngoing( qint64 overdue_msecs ) noexcept;

  /** @brief A stall of the main thread ended after duration_msecs: counted, kept if the worst, and the gauge back to 0. */
  void noteGuiStallEnded( qint64 duration_msecs ) noexcept;

  // Reading

  /** @brief Copies every counter out at once -- see NetworkStatsSnapshot for what "at once" does and does not promise. */
  [[nodiscard]] NetworkStatsSnapshot snapshot() const;

  /**
   * @brief Zeroes every counter and restarts the uptime clock.
   *
   * **The only way to read a worst-case over a chosen window**: a counter
   * diffs across two snapshots, but a maximum (the tick lateness) does not,
   * so an experiment that wants "the worst stall during *this* phase" has
   * to start the phase from zero.
   */
  void reset();

private:
  /**
   * @brief Folds lateness_msecs into target, keeping the larger -- the compare-exchange loop a "maximum" needs, since std::atomic has no fetch_max -- and stamps when_target with the wall clock when this sample became the worst.
   *
   * **Deliberately the wall clock, not m_since**: the point of the stamp
   * is to line up the worst tick of many instances on one machine (the
   * same second everywhere says "the machine", scattered seconds say "the
   * tick path"), and only the wall clock is shared between processes.
   * **Two atomics, not one pair**: each pair has a single writer, the
   * thread whose ticks it measures, so the stamp can follow the maximum
   * without a lock; a reader racing the two stores sees at worst the new
   * lateness with the previous stamp, for one snapshot.
   */
  static void recordWorstLateness( std::atomic<qint64>& target, std::atomic<qint64>& when_target, qint64 lateness_msecs ) noexcept;

  static constexpr std::size_t c_messageTypeCount = static_cast<std::size_t>( Message::Type::NumMessageTypes );

  /** @brief Whether message_type has a slot of its own in the per-type arrays. */
  [[nodiscard]] static bool isCountableType( Message::Type message_type ) noexcept;

  std::array<std::atomic<quint64>, c_messageTypeCount> m_messagesIn;
  std::array<std::atomic<quint64>, c_messageTypeCount> m_bytesIn;
  std::array<std::atomic<quint64>, c_messageTypeCount> m_messagesOut;
  std::array<std::atomic<quint64>, c_messageTypeCount> m_bytesOut;

  static constexpr std::size_t c_sendClassCount = static_cast<std::size_t>( SmartSendClass::Class::NumClasses );
  std::array<std::atomic<qint64>, c_sendClassCount> m_sendQueuedFrames{};  /**< Gauges: see countSendQueueChange(). */
  std::array<std::atomic<qint64>, c_sendClassCount> m_sendQueuedBytes{};
  std::array<std::atomic<qint64>, c_sendClassCount> m_sendQueuePeakLinkBytes{};
  std::array<std::atomic<quint64>, c_sendClassCount> m_sendQueueFramesWritten{};
  std::array<std::atomic<quint64>, c_sendClassCount> m_sendQueueBytesWritten{};
  std::atomic<quint64> m_sendQueueFramesDropped{ 0 };

  std::atomic<quint64> m_undecodableFramesIn{ 0 };
  std::atomic<quint64> m_undecodableBytesIn{ 0 };
  std::atomic<quint64> m_framesBelowOldestVersionIn{ 0 };

  std::atomic<quint64> m_handshakesCompleted{ 0 };
  std::atomic<quint64> m_dialsAttempted{ 0 };
  std::atomic<quint64> m_dialsFailed{ 0 };
  std::atomic<quint64> m_inboundAccepted{ 0 };

  std::array<std::atomic<quint64>, static_cast<std::size_t>( DialReason::NumDialReasons )> m_dialsByReason;
  std::array<std::atomic<quint64>, static_cast<std::size_t>( DialOutcome::NumDialOutcomes )> m_dialsByOutcome;
  std::atomic<quint64> m_dialsDeferred{ 0 };
  std::atomic<quint64> m_dialRequestsDroppedAlreadyConnected{ 0 };
  std::atomic<quint64> m_dialRetriesScheduled{ 0 };
  std::atomic<quint64> m_dialRetriesDroppedAtRecheck{ 0 };
  std::atomic<quint64> m_dialRetriesDialed{ 0 };
  std::atomic<quint64> m_dialRechecksPostponed{ 0 };
  std::atomic<quint64> m_defaultChatSendsRefused{ 0 };
  std::atomic<quint64> m_defaultChatCopiesFailed{ 0 };
  std::atomic<quint64> m_defaultChatPaceDropped{ 0 };
  std::atomic<quint64> m_strangerChatAckedDropped{ 0 };
  std::atomic<quint64> m_strangerChatBestEffortDropped{ 0 };
  std::atomic<quint64> m_chatMessagesUuidTaken{ 0 };
  std::atomic<quint64> m_witnessPingsSent{ 0 };
  std::atomic<quint64> m_silenceVerdictsByEvidence{ 0 };
  std::atomic<quint64> m_silenceVerdictsPeer{ 0 };
  std::atomic<quint64> m_silenceVerdictsMe{ 0 };
  std::atomic<quint64> m_connectionProblemsCleared{ 0 };
  std::atomic<quint64> m_judgmentsForgivenByLateTick{ 0 };
  std::atomic<qint64> m_connectionProblemsInterfaces{ 0 };
  std::atomic<quint64> m_peerChecksConfirmed{ 0 };
  std::atomic<quint64> m_peerChecksSent{ 0 };
  std::atomic<quint64> m_fileTransferStallsAsked{ 0 };
  std::atomic<quint64> m_fileTransferStallsGivenUp{ 0 };
  std::atomic<quint64> m_fileChunksFromAnotherPeer{ 0 };
  std::atomic<quint64> m_fileChunksOutOfBounds{ 0 };
  std::atomic<quint64> m_peerChecksReceived{ 0 };
  std::atomic<quint64> m_peerChecksActedOn{ 0 };
  std::atomic<quint64> m_linksProven{ 0 };
  std::atomic<quint64> m_linksKeyMismatch{ 0 };
  std::atomic<quint64> m_unknownTypesReceived{ 0 };
  std::atomic<quint64> m_relayEnvelopesHeld{ 0 };
  std::atomic<quint64> m_relayEnvelopesReleased{ 0 };
  std::atomic<quint64> m_relayEnvelopesExpired{ 0 };
  std::atomic<quint64> m_relayEnvelopesReplayedByCounter{ 0 };
  std::atomic<quint64> m_relayEnvelopesSentPlainOwnCard{ 0 };
  std::atomic<quint64> m_relayEnvelopesPlainRefused{ 0 };
  std::atomic<quint64> m_pluginDataReceived{ 0 };
  std::atomic<quint64> m_pluginDataDropped{ 0 };
  std::atomic<quint64> m_pluginDataDuplicates{ 0 };
  std::atomic<quint64> m_pluginDeliveriesFailed{ 0 };
  std::atomic<quint64> m_pluginDataHeld{ 0 };
  std::atomic<quint64> m_pluginInvitesSent{ 0 };
  std::atomic<quint64> m_pluginInvitesReceived{ 0 };
  std::atomic<quint64> m_pluginInvitesDropped{ 0 };
  std::atomic<quint64> m_pluginNonContactAttemptsQuiet{ 0 };
  std::atomic<quint64> m_pluginInvitesSuppressed{ 0 };
  std::atomic<quint64> m_pluginBridgeLaunches{ 0 };
  std::atomic<quint64> m_pluginBridgeLaunchesFailed{ 0 };
  std::atomic<quint64> m_pluginBridgeConnections{ 0 };
  std::atomic<quint64> m_pluginBridgeAuthFailed{ 0 };
  std::atomic<quint64> m_pluginBridgeCommandsRefused{ 0 };
  std::atomic<quint64> m_pluginBridgeOversize{ 0 };
  std::atomic<quint64> m_pluginBridgeBacklogDropped{ 0 };
  std::atomic<quint64> m_miniAppPagesServed{ 0 };
  std::atomic<quint64> m_miniAppRequestsRefused{ 0 };
  std::atomic<quint64> m_miniAppUpgradesRefused{ 0 };
  std::atomic<quint64> m_miniAppResumes{ 0 };
  std::atomic<quint64> m_liveChannelSent{ 0 };
  std::atomic<quint64> m_liveChannelFallbackSent{ 0 };
  std::atomic<quint64> m_liveChannelNotSent{ 0 };
  std::atomic<quint64> m_liveChannelReceived{ 0 };
  std::atomic<quint64> m_liveChannelFallbackReceived{ 0 };
  std::atomic<quint64> m_liveChannelOutOfOrder{ 0 };
  std::atomic<quint64> m_liveChannelReplayed{ 0 };
  std::atomic<quint64> m_liveChannelDroppedLate{ 0 };
  std::atomic<quint64> m_liveChannelAuthFailed{ 0 };
  std::atomic<quint64> m_liveChannelUnframed{ 0 };
  std::atomic<quint64> m_signingKeysPinned{ 0 };
  std::atomic<quint64> m_signingKeysRejected{ 0 };
  std::atomic<quint64> m_identityCardsIntroduced{ 0 };
  std::atomic<quint64> m_identityCardsDiscarded{ 0 };
  std::atomic<quint64> m_identityCardsRejected{ 0 };
  std::atomic<quint64> m_pinsKeptAgainstGossip{ 0 };
  std::atomic<quint64> m_linksRefusedOverTotal{ 0 };
  std::atomic<quint64> m_linksRefusedOverOtherKeyCeiling{ 0 };
  std::atomic<quint64> m_newIdentitiesRefused{ 0 };
  std::atomic<quint64> m_sendsWithheldFromAnotherKey{ 0 };
  std::atomic<quint64> m_legacyDialsWithheld{ 0 };
  std::atomic<quint64> m_legacyBeepsRepeated{ 0 };
  std::atomic<quint64> m_legacyBeepUnicastsSent{ 0 };
  std::atomic<quint64> m_legacyInboundRefusedForPassword{ 0 };
  std::atomic<quint64> m_identityCardRequestsSent{ 0 };
  std::atomic<quint64> m_identityCardsSent{ 0 };
  std::atomic<quint64> m_identityCardsReceived{ 0 };
  std::atomic<quint64> m_identityCardsUnasked{ 0 };
  std::atomic<quint64> m_unmetCardRowsSwept{ 0 };
  std::atomic<quint64> m_cardRowsRefused{ 0 };
  std::atomic<quint64> m_gossipHintsEvicted{ 0 };
  std::atomic<quint64> m_peerListAnswersCut{ 0 };
  std::atomic<quint64> m_sendQueueOverflows{ 0 };
  std::atomic<quint64> m_gossipHintKeyDisagreements{ 0 };
  std::atomic<quint64> m_relayedPeerListMessagesDropped{ 0 };
  std::atomic<quint64> m_identityRequestsThroughRelay{ 0 };
  std::atomic<quint64> m_groupSnapshotsSigned{ 0 };
  std::atomic<quint64> m_groupSnapshotsRefused{ 0 };
  std::atomic<quint64> m_groupDigestsSent{ 0 };
  std::atomic<quint64> m_groupRequestsSent{ 0 };
  std::atomic<quint64> m_groupSnapshotsAnswered{ 0 };
  std::atomic<quint64> m_groupInvitationsAccepted{ 0 };
  std::atomic<quint64> m_groupInvitationsDeclined{ 0 };
  std::atomic<quint64> m_groupAcceptancesRefused{ 0 };
  std::atomic<quint64> m_groupAdoptionsRefused{ 0 };
  std::atomic<quint64> m_groupInvitationsDropped{ 0 };
  std::atomic<quint64> m_announcesSent{ 0 };
  std::atomic<quint64> m_byesSent{ 0 };
  std::atomic<quint64> m_bootstrapAnswersSent{ 0 };
  std::atomic<quint64> m_unicastWritesLost{ 0 };
  std::atomic<quint64> m_announcesHeard{ 0 };
  std::atomic<quint64> m_announcesStale{ 0 };
  std::atomic<quint64> m_announcesRejected{ 0 };
  std::array<std::atomic<quint64>, static_cast<size_t>( SmartUnicastAnnounce::Kind::NumKinds )> m_unicastAnnouncesSent{};
  std::atomic<quint64> m_unicastAnnouncesAnswered{ 0 };
  std::atomic<quint64> m_unreachedAnswersSent{ 0 };
  std::atomic<quint64> m_knownAddressDialsSkipped{ 0 };
  std::atomic<quint64> m_notListedDatagramsDropped{ 0 };
  std::atomic<quint64> m_notListedLinksRefused{ 0 };
  std::atomic<quint64> m_hellosRefused{ 0 };
  std::atomic<quint64> m_discoveryDialsOffLinkDropped{ 0 };
  std::atomic<quint64> m_newcomerDialsRefused{ 0 };
  std::atomic<quint64> m_helloRefusalWarnings{ 0 };
  std::atomic<quint64> m_helloRefusalsHeld{ 0 };
  std::atomic<quint64> m_byesHeard{ 0 };
  std::atomic<quint64> m_discoveryDatagramsDropped{ 0 };
  std::atomic<quint64> m_discoveryDatagramsOtherPassword{ 0 };
  std::atomic<quint64> m_announcesOutOfSight{ 0 };
  std::atomic<quint64> m_dialsWithheldOutOfSight{ 0 };
  std::atomic<quint64> m_peersClosedOutOfSight{ 0 };
  std::atomic<quint64> m_peersClosedSightNotDeclared{ 0 };
  std::atomic<quint64> m_circlesHoldOverflows{ 0 };
  std::atomic<quint64> m_linksClosedByPeerOutOfSight{ 0 };
  std::atomic<quint64> m_groupCopiesWithdrawnOutOfSight{ 0 };
  std::atomic<quint64> m_legacyPeersRefusedOutOfSight{ 0 };
  std::atomic<quint64> m_legacyHandshakesEndedOutOfSight{ 0 };
  std::atomic<quint64> m_leasesExpired{ 0 };
  std::atomic<quint64> m_probesOnSilence{ 0 };
  std::atomic<quint64> m_connectRequestsSkipped{ 0 };
  std::atomic<quint64> m_announcedVersionRequests{ 0 };
  std::atomic<quint64> m_gossipEventsWithheld{ 0 };
  std::atomic<quint64> m_peerListRequestsForUnreached{ 0 };
  std::array<std::atomic<quint64>, static_cast<std::size_t>( PeerCheckProtocol::IgnoreReason::NumIgnoreReasons )> m_peerChecksIgnored{};
  std::atomic<qint64> m_dialQueuePeakDepth{ 0 };
  std::atomic<qint64> m_dialerInFlight{ 0 };
  std::atomic<qint64> m_dialQueueDepth{ 0 };
  std::atomic<qint64> m_prefixesGood{ 0 };
  std::atomic<qint64> m_prefixesFiltered{ 0 };

  std::atomic<qint64> m_announcePeriodMsecs{ 0 };
  std::atomic<qint64> m_outOfSightRedialsKept{ 0 }; /**< See setOutOfSightRedialsKept(). */
  std::atomic<qint64> m_announceHeardPeers{ 0 };

  std::atomic<qint64> m_keepaliveNativeConnections{ 0 };
  std::atomic<qint64> m_keepaliveIntervalMsecs{ 0 };
  std::atomic<qint64> m_keepaliveCalleeIdleMsecs{ 0 };
  std::atomic<qint64> m_keepaliveIdleDeadMsecs{ 0 };
  std::atomic<qint64> m_keepaliveAdoptedIntervalLinks{ 0 };
  std::atomic<qint64> m_keepaliveLargestAdoptedIntervalMsecs{ 0 };
  std::atomic<qint64> m_keepaliveHeardPaceLinks{ 0 };

  std::atomic<qint64> m_connectionsEstablished{ 0 };
  std::atomic<qint64> m_dialsInProgress{ 0 };

  std::atomic<qint64> m_worstCoreTickLatenessMsecs{ 0 };
  std::atomic<qint64> m_worstNetworkTickLatenessMsecs{ 0 };
  std::atomic<qint64> m_worstCoreTickAtMsecsSinceEpoch{ 0 };
  std::atomic<qint64> m_worstNetworkTickAtMsecsSinceEpoch{ 0 };

  std::atomic<quint64> m_guiStalls{ 0 };
  std::atomic<qint64> m_worstGuiStallMsecs{ 0 };
  std::atomic<qint64> m_worstGuiStallAtMsecsSinceEpoch{ 0 };
  std::atomic<qint64> m_guiStallOngoingMsecs{ 0 };

  /** What one heartbeat tick is supposed to cost -- see setTickIntervalMsecs(). */
  std::atomic<qint64> m_tickIntervalMsecs{ 1000 };

  /**
   * Since when the counters have been counting. Read from another thread
   * than the one that started it, which QElapsedTimer::elapsed() tolerates
   * (it only reads a clock and subtracts a value nothing mutates after
   * start()); reset() restarts it, and a snapshot racing that restart reads
   * either the old or the new origin, never a torn one.
   */
  QElapsedTimer m_since;
};

#endif // MM_NETWORKSTATS_H
