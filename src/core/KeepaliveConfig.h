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


#ifndef MM_KEEPALIVECONFIG_H
#define MM_KEEPALIVECONFIG_H

#include "EffortLevel.h"
#include "NetworkDefaults.h"

#include <QMetaType>
#include <QtGlobal>

/**
 * @struct KeepaliveConfig
 * @brief Every tunable number behind "is this peer still there", in one place.
 *
 * The same shape and the same reasons as GossipConfig (not one figure
 * of the scaling numbers is a literal), for the second family of
 * numbers: KeepaliveConfigStore names them, `beebeep.rc`'s `[Scaling]`
 * section, `--param=<name>=<value>` and the console's `set_parameter`
 * set them, and `network_stats` reports them.
 *
 * **These are what a ConnectionSocket is built with**, and so is the
 * one number of the dial discipline that belongs to the socket
 * rather than to SmartDialer: connectTimeoutMsecs. Core holds them
 * on its own thread and writes them into the
 * ConnectionSocketConfigStore every socket takes its snapshot from,
 * so a value changed at run time reaches the connections made
 * *after* it -- see Core::setNamedParameter().
 *
 * **Deliberately bare camelCase fields**: a plain data holder with no
 * invariant of its own, like ConnectionSocketConfig.
 */
struct KeepaliveConfig
{
  int pingIdleMsecs{ 5000 };      /**< Nothing read from a peer for this long sends it a keepalive Ping. Reads only: what we write to it proves nothing about it. */
  int pingRetryMsecs{ 7000 };     /**< Shortest interval between two Pings to the same peer while the silence lasts -- a NAT/firewall mapping kept alive, not a reliability mechanism. */
  int deadSilenceMsecs{ 21000 };  /**< Nothing read for this long and the link is dead and closed. Today's number, deliberately not stretched by the interim budget below. */
  int connectTimeoutMsecs{ NetworkDefaults::c_connectTimeoutMsecs }; /**< How long an outbound dial may stay connecting before we give up on it -- the TCP connect only, never the handshake after it (ConnectionSocketConfig::connectTimeoutMsecs); 7 s on Windows, 5 s elsewhere. */
  int probeSilenceMsecs{ 2000 };  /**< The probe on send: this much silence after a message the peer owes an answer to sends a Ping at once, and this much again with no answer reports the peer as not responding -- 4-6 s at any N, against deadSilenceMsecs to notice otherwise. */

  // The roles and the interim budget. Read live through the tick's
  // KeepaliveSchedule, never frozen into a socket's snapshot like the
  // five above.
  int calleePingIdleMsecs{ 7000 };    /**< The side that *accepted* the connection pings only after this much silence (the caller after pingIdleMsecs): while the caller is alive its Ping always arrives first, so the callee never pings. The gap stays unstretched. */
  int budgetPacketsPerSecond{ 25 };   /**< The keepalive budget: the interval stretches to 4 x connections / this, never below pingIdleMsecs. Preset by effortLevel. */
  int maxAdoptedIntervalMsecs{ 60000 }; /**< The slowest pace a link adopts from its peer's Pong (a hub stretched to 48 s tells its small peers so); a clamp on untrusted input, never a target. */
  int heardPingIdleMsecs{ 60000 };    /**< An idle link to a peer heard in broadcast pings after this much silence, never sooner than the formula -- its Announce is the liveness signal and the probe on silence the confirmation. 0 turns it off: every link on the formula. A hypothesis for the re-measurement; 60 s like maxAdoptedIntervalMsecs by coincidence, not by rule. */
  int connectionBudget{ 100 };        /**< Connections this node means to hold: stored and reported, enforced by nothing yet (an idle close, not built yet, will read it). Preset by effortLevel. */
  EffortLevel effortLevel{ EffortLevel::Normal }; /**< The user's Normal / High / Max, the preset of the two budgets above; an explicit budget overrides it. */

  // The witnesses (SmartSilenceJudge).
  int witnessCount{ 2 };               /**< Peers on the same interface asked when a probed peer is silent and nothing else was read: 0 turns the witnesses off (a silent peer is reported at once, as with no witnesses). */
  int witnessTimeoutMsecs{ 2000 };     /**< How long a round of witness Pings is given to answer. */
  int witnessSecondRoundSize{ 5 };     /**< More peers asked when the first round said nothing, before concluding "me" -- the verdict that silences everybody. */
  int witnessRecentReadMsecs{ 30000 }; /**< A peer is a witness only if it was read from within this: one silent for longer proves nothing either way. */
  int witnessLateTickMsecs{ 3000 };    /**< A network tick this late means we stalled: every open judgment is dropped and every probe restarted, instead of condemning everybody at once. */

  // "Please check X" to a group's other members (SmartPeerCheck).
  int hintConfirmMsecs{ 2000 };         /**< After a peer is reported not responding on read-backed evidence, one more Ping goes to it; this much further silence makes the sender sure enough to tell the group. */
  int hintMaxRecipients{ 20 };          /**< Members told about one suspect, picked at random among those online over a direct link: 0 turns sending hints off. */
  int hintJitterMsecs{ 2000 };          /**< A received hint's probe waits a random [0, this): a hundred members never ping X in the same millisecond. */
  int hintRecentReadMsecs{ 2000 };      /**< A hint about a peer read from within this is ignored: it answered us just now. */
  int hintSenderIntervalMsecs{ 10000 }; /**< At most one hint acted on per sender per this interval -- untrusted input. */
  int hintMaxPending{ 32 };             /**< Checks waiting for their jitter, at most: 0 turns acting on hints off. */

  // The link's send scheduler, handed to every new link through ConnectionSocketConfig.
  int linkWriteHighWaterBytes{ 131072 };  /**< Frames go from a link's queues to QTcpSocket only while its buffer holds less than this; 0 turns the queues off (every frame written at once). */
  int linkKernelUnsentLowatBytes{ 32768 }; /**< TCP_NOTSENT_LOWAT where the platform has it: the kernel's unsent bytes, bounded; 0 leaves the kernel's own. */
  int linkMediaBytesPerBulkFrame{ 262144 }; /**< While Media and Bulk both wait, one Bulk frame after this many Media bytes; 0: Bulk waits for Media to empty. */
  int linkQueueMaxBytes{ 32 * 1024 * 1024 }; /**< Control and Media bytes waiting for one link, at most: one more and the link is a peer that does not read, closed; 0: no bound. */

  // Inbound Hellos that do not open under the network password (SmartHelloRefusals), handed to NetworkManager through ConnectionSocketConfig.
  int helloRefusalWindowMsecs{ 600000 }; /**< A host's window of refusals, from its first one. */
  int helloRefusalWarnCount{ 10 };       /**< Refusals of one host in its window that log one warning and make it insisting; 0 turns both off. */
  int helloRefusalDelayMsecs{ 5000 };    /**< An insisting host's refusal is held this long, and it has one handshake at a time; 0 holds nothing. */
  int helloRefusalMaxHosts{ 1024 };

  // A BeeBEEP under another network password on a private network (SmartOtherPasswordHosts), handed to NetworkManager through ConnectionSocketConfig.
  int otherPasswordConfirmMsecs{ 5000 };   /**< A host counts from a failing datagram or Hello this long after its first. */
  int otherPasswordWindowMsecs{ 600000 };  /**< A host leaves after this long with no failure. */
  int otherPasswordMaxHosts{ 256 };        /**< Hosts tracked at once. */

  // Every discovery write refused as unreachable (SmartLocalNetworkReach: macOS's Local Network permission refused), handed to NetworkManager through ConnectionSocketConfig.
  int localNetworkRefusedRounds{ 3 };      /**< Refused rounds in a row before the state is in force. */
  int localNetworkRefusedMsecs{ 10000 };   /**< ...the first of them at least this long ago. */

  // Before a peer's identity is confirmed, handed to the connections and to NetworkManager through their configs.
  int pendingBytesBeforeIdentityMax{ 4 * 1024 * 1024 }; /**< Bytes of messages a connection holds before its peer's identity is confirmed; past it, a Bye TooMuchBeforeIdentity. TCP links follow a change; Bluetooth links take it at the Bluetooth start. */
  int inboundNotReadyMax{ NetworkDefaults::c_inboundNotReadyMax };          /**< Accepted connections not ready for use yet, from every host together; one more is refused at once. */

  // The circles hold (Core's PendingSightTable): a peer linked for the first time, held until its circles are judged.
  int lastSeenSaveIntervalMsecs{ 60000 }; /**< A peer's "last seen" moves at every message heard from it, and is written at most once in this per peer (and at its drop and our stop): what a crash or a power cut can lose. */
  int circlesHoldWaitMsecs{ static_cast<int>( NetworkDefaults::c_identityWaitMsecs ) }; /**< How long a held peer has to declare its circles; past it, its links close (SightNotDeclared). The same wait bounds our preferences on their way to a peer. */
  int circlesHoldBytesPerPeer{ 1024 * 1024 };      /**< Bytes one held peer may send before declaring its circles; past it, its links close. */
  int circlesHoldBytesTotal{ 16 * 1024 * 1024 };   /**< Bytes every held peer together may wait with; past it, the largest holder is closed until the new message fits. */

  // A peer's preferences applied (Core, SmartNewestPace): a leading-and-trailing pace per peer.
  int preferencesPaceCount{ 4 };            /**< A peer's preferences applied at once within one window; past them, the newest waits for the window's end. */
  int preferencesPaceWindowMsecs{ 60000 };  /**< ...the window, from the first one applied. */

  // A peer's presence status applied (Core, SmartNewestPace): the same pace, its own numbers.
  int presencePaceCount{ 4 };               /**< A peer's presence statuses applied at once within one window; past them, the newest waits for the window's end. */
  int presencePaceWindowMsecs{ 60000 };     /**< ...the window, from the first one applied. */

  // A deliberate close after our Bye, handed to the connections and to NetworkManager through their configs.
  int closeLingerMsecs{ 2000 };     /**< After our Bye the write side is shut down and the peer's bytes read and thrown away until its end comes, at most this long; then the socket closes. 0: closed at once, the Bye at risk where unread bytes reset the link. */
  int closeLingerMaxPerHost{ 4 };   /**< Sockets lingering so toward one host, at most; one more is closed at once. */
  int closeLingerMax{ 64 };         /**< Sockets lingering so from every host together, at most; one more is closed at once. */

  // A Debug build's only: a released BeeBEEP ignores it in the rc and refuses it on the command line and the console.
  int clearLinksAllowed{ 0 };            /**< Not 0: new links accept a peer that asks for a clear link (LinkEncryptionRule::forClearLinksAllowed()), to read a wire capture. Debug only. */      /**< Hosts whose refusals are counted at once; past it a new one replaces an expired window, else the oldest. */
};

Q_DECLARE_METATYPE( KeepaliveConfig )

#endif // MM_KEEPALIVECONFIG_H
