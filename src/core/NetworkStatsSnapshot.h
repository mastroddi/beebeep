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


#ifndef MM_NETWORKSTATSSNAPSHOT_H
#define MM_NETWORKSTATSSNAPSHOT_H

#include "DialOutcome.h"
#include "DialReason.h"
#include "Message.h"
#include "MessageTypeTraffic.h"
#include "SmartSendClass.h"

#include <QHash>
#include <QString>
#include <QtGlobal>

#include <array>

/**
 * @struct NetworkStatsSnapshot
 * @brief One coherent read of every NetworkStats counter, taken by NetworkStats::snapshot().
 *
 * **Plain numbers, not atomics**: the live counters are written from the
 * network thread and read from whichever thread asks (the console's, the
 * GUI's), so a reader copies them out once and then works on a value it
 * owns, instead of re-reading a moving target field by field while it
 * builds a reply.
 *
 * **Not an instantaneous truth, and deliberately so**: the counters are
 * read one after another without a lock, so a snapshot taken while
 * traffic is flowing can hold a byte count from just after a message
 * count. For a measurement that samples every few seconds that skew is
 * irrelevant, and it costs no lock on the network thread's own hot path,
 * which is the point.
 */
struct NetworkStatsSnapshot
{
  /** Indexed by Message::Type's own numeric value; Message::Type::Undefined has no slot (see undecodableFramesIn). */
  std::array<MessageTypeTraffic, static_cast<std::size_t>( Message::Type::NumMessageTypes )> traffic{};

  /** The links' send queues, indexed by SmartSendClass::Class: gauges of what waits now, summed over links. */
  std::array<qint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> sendQueuedFrames{};
  std::array<qint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> sendQueuedBytes{};
  std::array<qint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> sendQueuePeakLinkBytes{}; /**< The deepest one link's queue of that class has been, in bytes, since counting started (reset() clears it). */
  std::array<quint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> sendQueueFramesWritten{}; /**< Frames handed from the queues to the sockets. */
  std::array<quint64, static_cast<std::size_t>( SmartSendClass::Class::NumClasses )> sendQueueBytesWritten{};
  quint64 sendQueueFramesDropped{ 0 }; /**< Frames still queued when their link closed. */

  quint64 undecodableFramesIn{ 0 }; /**< Frames received whole but not decodable into a Message (malformed, version below the oldest readable, unknown type). */
  quint64 undecodableBytesIn{ 0 };  /**< Wire bytes those frames occupied. */
  quint64 framesBelowOldestVersionIn{ 0 }; /**< Of undecodableFramesIn, the frames whose version is below Message's oldest readable one -- dropped, the connection kept. */

  quint64 handshakesCompleted{ 0 }; /**< Connections that reached a usable session key since counting started, inbound and outbound together. */
  quint64 dialsAttempted{ 0 };      /**< Outbound connection attempts started (NetworkManager::attemptConnectionTo()). */
  quint64 dialsFailed{ 0 };         /**< Outbound attempts that went away without ever completing a handshake -- a filtered address, a refusal, a peer that vanished. */
  quint64 inboundAccepted{ 0 };     /**< Inbound TCP connections accepted, whether or not they went on to handshake. */

  /** Dials started, per DialReason (indexed by its value): what asked for the SYNs dialsAttempted counts. */
  std::array<quint64, static_cast<std::size_t>( DialReason::NumDialReasons )> dialsByReason{};
  /** Dials settled, per DialOutcome (indexed by its value). A dial we ended ourselves (shutdown, network down) has no outcome, so these add up to at most dialsAttempted - dialsInProgress. */
  std::array<quint64, static_cast<std::size_t>( DialOutcome::NumDialOutcomes )> dialsByOutcome{};
  quint64 dialsDeferred{ 0 };                       /**< Dial requests the budget did not let through at once. */
  quint64 dialRequestsDroppedAlreadyConnected{ 0 }; /**< Dial requests dropped because a connection to that address already exists. */
  quint64 dialRetriesScheduled{ 0 };                /**< Failed dials queued again under the busy curve or the backoff. */
  quint64 dialRetriesDroppedAtRecheck{ 0 };         /**< Retries found no longer worth dialing when their turn came -- the peer connected meanwhile, mostly -- at no SYN's cost. */
  quint64 dialRetriesDialed{ 0 };                   /**< Retries that actually dialed (also counted in dialsAttempted). */
  quint64 dialRechecksPostponed{ 0 };               /**< Re-checks at dequeue that found the address held only by a connection not yet handshaked, and postponed the entry. */
  quint64 defaultChatSendsRefused{ 0 };             /**< Messages to the room of whoever is online now refused above its cap. */
  quint64 defaultChatCopiesFailed{ 0 };             /**< Copies of the room's messages still unacknowledged at DefaultChatConfig::copyDeadlineMsecs, turned "not delivered". */
  quint64 defaultChatPaceDropped{ 0 };              /**< The room's messages dropped on arrival, unacknowledged: their sender was over the pace (SmartDefaultChatPace). */
  quint64 strangerChatAckedDropped{ 0 };            /**< A non-contact's messages, edits, deletions and poll changes in a private chat dropped on arrival, unacknowledged: over its pace (SmartStrangerChatPace). */
  quint64 strangerChatBestEffortDropped{ 0 };       /**< A non-contact's typing, reactions, reads and read requests in a private chat dropped on arrival: over its pace. */
  quint64 chatMessagesUuidTaken{ 0 };               /**< Received messages refused, unacknowledged: their uuid names a stored row of another sender or another chat. */
  quint64 witnessPingsSent{ 0 };                    /**< Witnesses pinged by SmartSilenceJudge, both rounds. */
  quint64 silenceVerdictsByEvidence{ 0 };           /**< Silent peers judged "X" from a read already there, no witness asked -- in a busy mesh nearly the only path. */
  quint64 silenceVerdictsPeer{ 0 };                 /**< Silent peers judged "X" after witnesses, or with nobody to ask. */
  quint64 silenceVerdictsMe{ 0 };                   /**< Silent peers judged "me". */
  quint64 connectionProblemsCleared{ 0 };           /**< Interfaces that left "connection problems" at a byte read on them. */
  quint64 judgmentsForgivenByLateTick{ 0 };         /**< Open judgments a late network tick dropped. */
  qint64 connectionProblemsInterfaces{ 0 };         /**< Gauge: interfaces in "connection problems" now. */
  quint64 peerChecksConfirmed{ 0 };                 /**< Suspects confirmed by the second Ping -- sure enough to tell the group. */
  quint64 fileTransferStallsAsked{ 0 };             /**< Downloads with a live link and no chunk for their wait that asked their sender again. */
  quint64 fileTransferStallsGivenUp{ 0 };            /**< Downloads that asked fileTransferStallAsksMax times with no chunk in between and stopped asking until a link-up. */
  quint64 fileChunksFromAnotherPeer{ 0 };           /**< File chunks from a peer other than the download's sender, dropped unwritten. */
  quint64 fileChunksOutOfBounds{ 0 };               /**< File chunks outside their offer's declared size, each failing its download. */
  quint64 peerChecksSent{ 0 };                      /**< PeerCheck messages sent. */
  quint64 peerChecksReceived{ 0 };                  /**< PeerCheck messages received. */
  quint64 peerChecksActedOn{ 0 };                   /**< Received hints that sent our own Ping to the suspect. */
  quint64 linksProven{ 0 };                         /**< Direct links whose handshake proved the key pinned for their user. */
  quint64 linksKeyMismatch{ 0 };                    /**< Direct links whose handshake proved another key (rejected, changed or mismatch alike). */
  quint64 unknownTypesReceived{ 0 };                /**< Messages of a type this build does not know, direct or relayed. */
  quint64 relayEnvelopesHeld{ 0 }; /**< Relay: a Relay envelope addressed here held, still sealed, because its origin's E2E key was not here yet. */
  quint64 relayEnvelopesReleased{ 0 }; /**< Relay: a held Relay envelope opened once its origin's key was pinned. */
  quint64 relayEnvelopesExpired{ 0 }; /**< Relay: a held Relay envelope dropped: its origin's key did not come in time, or a bound made room (the eviction counts here too). */
  quint64 relayEnvelopesReplayedByCounter{ 0 }; /**< Relay: a sealed envelope that opened, refused by its replay counter (0, taken already, or older than the window): a hop's replay, or one copy of two routes past the window. The opened envelopes' memory refuses a repeated id apart, uncounted. */
  quint64 relayEnvelopesSentPlainOwnCard{ 0 };      /**< Relay: envelopes this node originated in clear carrying its own identity card (the key bootstrap). */
  quint64 relayEnvelopesPlainRefused{ 0 };          /**< Relay: envelopes in clear dropped here, addressed here or to forward, wrapping anything but their origin's own identity card. */
  quint64 pluginDataReceived{ 0 };                  /**< Plugins: PluginData messages decoded and handed to the plugin host. */
  quint64 pluginDataDropped{ 0 };                   /**< Plugins: PluginData messages dropped -- unknown kind, malformed, or refused by the host; the connection stays open. */
  quint64 pluginDataDuplicates{ 0 };                /**< Plugins: PluginData already received from that sender in that session -- dropped, acked again. */
  quint64 pluginDeliveriesFailed{ 0 };              /**< Plugins: Bounded messages that reached their deadline unacked. */
  quint64 pluginDataHeld{ 0 };                      /**< Plugins: data for a session known here but not running -- held by its sender, neither delivered nor acked. */
  quint64 pluginInvitesSent{ 0 };                   /**< Plugins: invitations to a plugin session sent, one per invitee. */
  quint64 pluginInvitesReceived{ 0 };               /**< Plugins: invitations received and taken (shown, or answered busy/unavailable by this side). */
  quint64 pluginInvitesDropped{ 0 };                /**< Plugins: invitations dropped silently, over maxPendingInvitesFromContact. */
  quint64 pluginNonContactAttemptsQuiet{ 0 };       /**< Plugins: a non-contact's lines written already read, within nonContactAttemptLineSecs of one notified. */
  quint64 pluginInvitesSuppressed{ 0 };             /**< Plugins: invitations answered unavailable with nothing shown, the rc policy disabling their category or every plugin. */
  quint64 pluginBridgeLaunches{ 0 }; /**< Plugins: an external plugin's app launched for a session. */
  quint64 pluginBridgeLaunchesFailed{ 0 }; /**< Plugins: an external plugin's app that could not be launched, or the bridge could not listen for it. */
  quint64 pluginBridgeConnections{ 0 }; /**< Plugins: a connection to the plugin bridge authenticated by its launch's token. */
  quint64 pluginBridgeAuthFailed{ 0 }; /**< Plugins: a connection to the plugin bridge closed before or at its auth: a wrong, expired or used token, another command first, too many waiting, too slow. */
  quint64 pluginBridgeCommandsRefused{ 0 }; /**< Plugins: a bridge command refused by the guard: another session's id, or a participant outside the session. */
  quint64 pluginBridgeOversize{ 0 }; /**< Plugins: a bridge event dropped because its line would exceed [Plugins] bridgeMaxLineBytes. */
  quint64 pluginBridgeBacklogDropped{ 0 }; /**< Plugins: a datum dropped, never acked, from a session's held backlog over [Plugins] bridgeBacklogMax (the oldest goes). */
  quint64 miniAppPagesServed{ 0 }; /**< Plugins: a file of a mini-app bundle (or its beebeep.js) served to a page on the loopback server. */
  quint64 miniAppRequestsRefused{ 0 }; /**< Plugins: a request to the mini-app server refused: an unknown path (404), a foreign Host header (421), a method other than GET (405). */
  quint64 miniAppUpgradesRefused{ 0 }; /**< Plugins: a WebSocket upgrade refused by the mini-app server: a wrong Host or Origin, an unknown session path, another bundle's port. */
  quint64 miniAppResumes{ 0 }; /**< Plugins: a mini-app page that came back with its resume token within [Plugins] miniAppReconnectSecs (a reload, a view recreated). */
  quint64 liveChannelSent{ 0 };                   /**< Plugins, LiveChannel: a frame sent as a UDP datagram. */
  quint64 liveChannelFallbackSent{ 0 };           /**< Plugins, LiveChannel: a frame sent on the TCP fallback (Message::Type::LiveChannelFrame, a direct link only). */
  quint64 liveChannelNotSent{ 0 };                /**< Plugins, LiveChannel: a frame not sent: no path to that participant (no UDP proof and no direct link -- a relayed channel is not built yet). */
  quint64 liveChannelReceived{ 0 };               /**< Plugins, LiveChannel: a frame received as a UDP datagram, opened and fresh. */
  quint64 liveChannelFallbackReceived{ 0 };       /**< Plugins, LiveChannel: a frame received on the TCP fallback, opened and fresh. */
  quint64 liveChannelOutOfOrder{ 0 };             /**< Plugins, LiveChannel: a frame opened below its stream's highest sequence, inside the replay window: delivered. */
  quint64 liveChannelReplayed{ 0 };               /**< Plugins, LiveChannel: a frame opened that its stream's window had already seen (a replay, or the other path's copy): dropped. */
  quint64 liveChannelDroppedLate{ 0 };            /**< Plugins, LiveChannel: a frame opened but older than its stream's replay window: dropped. */
  quint64 liveChannelAuthFailed{ 0 };             /**< Plugins, LiveChannel: a frame whose AES-256-GCM seal did not open (tampered, another key): dropped silently. */
  quint64 liveChannelUnframed{ 0 };               /**< Plugins, LiveChannel: a datagram or fallback frame refused before any crypto -- another magic or format, bad flags, an unknown token: dropped silently. */
  quint64 signingKeysPinned{ 0 };                   /**< Signing keys pinned for a peer, first or replacing. */
  quint64 signingKeysRejected{ 0 };                 /**< Signing keys dropped for a binding that did not verify. */
  quint64 identityCardsIntroduced{ 0 };             /**< Cards whose keys were pinned as introduced. */
  quint64 identityCardsDiscarded{ 0 };              /**< Cards carrying a key other than a pinned one. */
  quint64 identityCardsRejected{ 0 };               /**< Cards malformed, failing their own signature, or asked for as a group member's and not with the keys its admin signed. */
  quint64 pinsKeptAgainstGossip{ 0 };               /**< Gossip reports (an entry, a third peer's card) of another key than a pin, discarded. */
  quint64 linksRefusedOverTotal{ 0 }; /**< Links refused: past maxIdentifiedLinks, neither a Contact's nor a Verified pin's. */
  quint64 linksRefusedOverOtherKeyCeiling{ 0 }; /**< Links refused: one more not proving its user's pinned key, past maxOtherKeyLinksPerUser. */
  quint64 newIdentitiesRefused{ 0 }; /**< Links refused: a new identity over its host's pace (SmartNewIdentityPace). */
  quint64 sendsWithheldFromAnotherKey{ 0 };         /**< Sends to a person whose every live link proves another key than the pin, withheld. */
  quint64 legacyBeepsRepeated{ 0 };                 /**< The old BEE-BEEP sent again at its period (AnnounceConfig::legacyBeepPeriodSecs). */
  quint64 legacyBeepUnicastsSent{ 0 };              /**< BEE-BEEPs sent by unicast: to the hosts to contact, or in a search's runs. */
  quint64 legacyInboundRefusedForPassword{ 0 };     /**< 5.x dials in refused for another network password; each address logged once a run. */
  quint64 legacyDialsWithheld{ 0 };                 /**< 5.x dials withheld: a network password set, the address from a 5.x datagram, Bonjour record or silent native dial. */
  quint64 identityCardRequestsSent{ 0 };            /**< Requests sent for the cards of people known only by gossip. */
  quint64 identityCardsSent{ 0 };                   /**< Cards handed over in answer to a request. */
  quint64 identityCardsReceived{ 0 };               /**< Cards received in answer to our own requests, then judged. */
  quint64 relayedPeerListMessagesDropped{ 0 }; /**< A peer-list gossip, digest or request that arrived through a relay, dropped: each travels only over a direct link. */
  quint64 gossipHintKeyDisagreements{ 0 }; /**< A second report of another E2E key for someone known only by gossip: the first is kept. */
  quint64 gossipHintsEvicted{ 0 }; /**< Someone known only by gossip forgotten because the table of them was full. */
  quint64 peerListAnswersCut{ 0 }; /**< Our peer list answered with its first GossipPayload::c_maxEntries, not as a full list. */
  quint64 sendQueueOverflows{ 0 }; /**< Links closed because what waited for them passed linkQueueMaxBytes: peers that do not read. */
  quint64 cardRowsRefused{ 0 }; /**< A verified identity card, or a sealed envelope opening with a gossiped key, that made no row: its neighbour had already made as many as it may, or its person is out of sight of our circles. */
  quint64 unmetCardRowsSwept{ 0 }; /**< A row made from a card, never met and named by nothing, erased after its active days. */
  quint64 identityCardsUnasked{ 0 };                /**< Cards in an answer we did not ask that peer for, dropped. */
  quint64 identityRequestsThroughRelay{ 0 };        /**< UserIdentityRequests sent through a relay for a newer profile version an envelope carried. */
  quint64 groupSnapshotsSigned{ 0 };                /**< Snapshots received with a newer aspect whose signature verified. */
  quint64 groupSnapshotsRefused{ 0 };               /**< Snapshots with a newer aspect nobody spoke for. */
  quint64 groupDigestsSent{ 0 };                    /**< GroupDigests posted at connect, in place of one snapshot per shared group. */
  quint64 groupRequestsSent{ 0 };                   /**< GroupRequests posted for the groups whose digest differed or that we do not hold. */
  quint64 groupSnapshotsAnswered{ 0 };              /**< Snapshots posted in answer to a GroupRequest. */
  quint64 groupInvitationsAccepted{ 0 };     /**< Acceptances of our invitations completed (the invitee added, or found a member already). */
  quint64 groupInvitationsDeclined{ 0 };     /**< Declines of our invitations. */
  quint64 groupAcceptancesRefused{ 0 };      /**< Acceptances whose signature or card did not verify. */
  quint64 groupAdoptionsRefused{ 0 };        /**< Snapshots naming us of a group we hold no acceptance for. */
  quint64 groupInvitationsDropped{ 0 };      /**< Invitations from non-Contacts dropped by Privacy/DropGroupInvitationsFromNonContacts. */
  quint64 announcesSent{ 0 };             /**< Announces this node sent (the burst, renewals, immediate ones). */
  quint64 byesSent{ 0 };                  /**< Byes this node sent, repeats included. */
  quint64 bootstrapAnswersSent{ 0 };      /**< Our last Announce sent in unicast to a newcomer. */
  quint64 unicastWritesLost{ 0 };         /**< Discovery: unicast datagrams the socket tried and wrote less than whole (a full send buffer): lost, never tried again. */
  quint64 announcesHeard{ 0 };            /**< Announces that passed every check on the network thread. */
  quint64 announcesStale{ 0 };            /**< Announces and Byes whose counter was not above the last one accepted from that pair, or a Bye from nobody heard -- repeats and replays, dropped without a verify. */
  quint64 announcesRejected{ 0 };         /**< Announces and Byes whose signature did not verify, or that found this tick's verify budget spent. */
  quint64 byesHeard{ 0 };                 /**< Byes that verified. */
  quint64 unicastAnnouncesSentToSavedAddresses{ 0 }; /**< First contact: unicast Announces to the saved addresses of known peers. */
  quint64 unicastAnnouncesSentToSubnetLines{ 0 };    /**< First contact: unicast Announces to the subnet lines of the hosts file. */
  quint64 unicastAnnouncesSentToOwnSubnet{ 0 };      /**< First contact: unicast Announces over our own subnet. */
  quint64 unicastAnnouncesAnswered{ 0 };   /**< First contact: accepted Announces from an address a run announced to in that round, once per address and round. */
  quint64 unreachedAnswersSent{ 0 };       /**< Renewals of a pair our dials never reached, answered by unicast (SmartUnreachedAnswer). */
  quint64 knownAddressDialsSkipped{ 0 };   /**< First contact: saved addresses not dialed at a start, their peer linked during the wait. */
  quint64 notListedDatagramsDropped{ 0 };  /**< `[HostsFile] AcceptOnlyFromListed`: discovery datagrams from an address off the administrator's list, dropped unread. */
  quint64 discoveryDialsOffLinkDropped{ 0 }; /**< Discovery dials not followed: outside every network we joined, answering no unicast Announce of ours. */
  quint64 newcomerDialsRefused{ 0 };       /**< Discovery dials toward identities not yet known refused by the newcomer budget. */
  quint64 hellosRefused{ 0 };             /**< Inbound Hellos that did not open under the network password: another password, or a guess. */
  quint64 helloRefusalWarnings{ 0 };      /**< Hosts that reached the warning count of such Hellos in their window: one warning each per window. */
  quint64 helloRefusalsHeld{ 0 };         /**< Refusals held back before they were sent, to a host that insists. */
  quint64 notListedLinksRefused{ 0 };      /**< `[HostsFile] AcceptOnlyFromListed`: links with an address off the administrator's list refused, inbound or a dial. */
  quint64 discoveryDatagramsDropped{ 0 }; /**< Discovery datagrams that did not unframe or decode -- another group's password, another version, garbage. */
  quint64 discoveryDatagramsOtherPassword{ 0 }; /**< Of those, a BeeBEEP's under another network password (DiscoveryDatagramRefusal), on any network. */
  quint64 announcesOutOfSight{ 0 };       /**< Announces Core heard from an installation out of sight of our circles: no claim. */
  quint64 dialsWithheldOutOfSight{ 0 };   /**< Dials not made, their peer out of sight by what it last declared. */
  quint64 peersClosedOutOfSight{ 0 };     /**< Peers whose links Core closed with a Bye OutOfSight, once per peer. */
  quint64 peersClosedSightNotDeclared{ 0 }; /**< Peers whose links Core closed with a Bye SightNotDeclared: no circles declared in time, or no room left in the hold. */
  quint64 circlesHoldOverflows{ 0 };       /**< Of those, the peers closed for the hold's room: its count, its bytes, or the largest at the total. */
  quint64 linksClosedByPeerOutOfSight{ 0 }; /**< Links that ended on the peer's Bye saying we are out of its sight. */
  quint64 groupCopiesWithdrawnOutOfSight{ 0 }; /**< Undelivered copies of our group messages withdrawn, their member found out of sight. */
  quint64 legacyPeersRefusedOutOfSight{ 0 };    /**< BeeBEEP 5 peers our circles do not accept: refused at their HELLO, or closed when our circles changed. */
  quint64 legacyHandshakesEndedOutOfSight{ 0 }; /**< Dials to a BeeBEEP 5 peer it aborted right after our HELLO, sharing none of our circles by what it last declared. */
  quint64 leasesExpired{ 0 };             /**< Uuids that lost their last claim in the lease table. */
  quint64 probesOnSilence{ 0 };           /**< Links probed because their peer's Broadcast claim expired while they were up. */
  quint64 connectRequestsSkipped{ 0 };    /**< Connect-time identity/profile/avatar requests not sent -- the announced version equals ours. */
  quint64 announcedVersionRequests{ 0 };  /**< Requests sent because a linked peer announced a newer profile or avatar. */
  quint64 gossipEventsWithheld{ 0 };      /**< Gossip events not sent to a recipient heard on the subject's own interface. */
  quint64 peerListRequestsForUnreached{ 0 }; /**< PeerListRequests sent for a peer heard first-hand but reached by no link and no route. */
  QHash<QString, quint64> peerChecksIgnored;        /**< Received hints that led to no probe, by PeerCheckProtocol::ignoreReasonName(). */
  qint64 dialQueuePeakDepth{ 0 };                   /**< The deepest the dial queue has been since counting started -- a maximum, like the tick lateness, not a counter. */
  qint64 dialerInFlight{ 0 };                       /**< Gauge: dials SmartDialer let through and that have not ended -- must always equal dialsInProgress. */
  qint64 dialQueueDepth{ 0 };                       /**< Gauge: dial requests waiting in SmartDialer's queue right now. */
  qint64 prefixesGood{ 0 };                         /**< Gauge: prefixes the dialer's memory holds as Good (an outbound handshake there). */
  qint64 prefixesFiltered{ 0 };                     /**< Gauge: prefixes it holds as Filtered (timeouts and no success): proactive dials there are on demand only. */

  qint64 announcePeriodMsecs{ 0 }; /**< Gauge: the announcement period P last chosen. */
  qint64 outOfSightRedialsKept{ 0 }; /**< Gauge: peers kept to be dialed when our circles bring them into sight. */
  qint64 announceHeardPeers{ 0 };  /**< Gauge: N_local it was chosen from. */

  qint64 keepaliveNativeConnections{ 0 }; /**< Gauge: handshaked native connections the keepalive schedule was last computed from. */
  qint64 keepaliveIntervalMsecs{ 0 };     /**< Gauge: the keepalive interval in force -- the caller's threshold, max( pingIdle, 4 x connections / budget ). */
  qint64 keepaliveCalleeIdleMsecs{ 0 };   /**< Gauge: the callee's threshold in force. */
  qint64 keepaliveAdoptedIntervalLinks{ 0 };        /**< Gauge: links running slower than our own schedule because the peer's Pong said so. */
  qint64 keepaliveLargestAdoptedIntervalMsecs{ 0 }; /**< Gauge: the slowest such pace, clamped. */
  qint64 keepaliveHeardPaceLinks{ 0 };              /**< Gauge: links idling at the heard pace -- their peer heard in broadcast. */
  qint64 keepaliveIdleDeadMsecs{ 0 };     /**< Gauge: the stretched idle dead time in force (a written-to peer still dies at the unstretched one). */

  qint64 connectionsEstablished{ 0 }; /**< Gauge: connections holding a live session key right now. */
  qint64 dialsInProgress{ 0 };        /**< Gauge: outbound attempts started and not yet settled either way. */

  qint64 worstCoreTickLatenessMsecs{ 0 };    /**< Worst lateness ever observed on Core's own thread between two heartbeat ticks -- the event-loop stall. */
  qint64 worstNetworkTickLatenessMsecs{ 0 }; /**< The same, measured on the network thread. */
  qint64 worstCoreTickAtMsecsSinceEpoch{ 0 };    /**< Wall clock (milliseconds since the epoch) of the tick worstCoreTickLatenessMsecs belongs to; 0 while no tick has been late. The wall clock so that several instances on one machine can be lined up -- see NetworkStats::recordWorstLateness(). */
  qint64 worstNetworkTickAtMsecsSinceEpoch{ 0 }; /**< The same, for the network thread. */

  quint64 guiStalls{ 0 };                    /**< Stalls of the main thread that ended: GuiStallWatchdog's probe unanswered past guiStallWarnMsecs. */
  qint64 worstGuiStallMsecs{ 0 };            /**< The longest of them -- a maximum, like the tick lateness. */
  qint64 worstGuiStallAtMsecsSinceEpoch{ 0 }; /**< Wall clock of the end of worstGuiStallMsecs' stall; 0 while none. */
  qint64 guiStallOngoingMsecs{ 0 };          /**< Gauge: how long the stall under way has lasted so far; 0 while the main thread answers. */

  qint64 uptimeMsecs{ 0 }; /**< Milliseconds since counting started (process start, or the latest NetworkStats::reset()) -- the denominator for every rate derived from the counters above. */
};

#endif // MM_NETWORKSTATSSNAPSHOT_H
