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

#ifndef MM_CONNECTIONSOCKETCONFIG_H
#define MM_CONNECTIONSOCKETCONFIG_H

#include "HelloSeal.h"
#include "NetworkDefaults.h"

#include <QByteArray>

/**
 * @enum EncryptionPolicy
 * @brief Local stance on encryption for a connection, negotiated against the peer's own stance during the Hello handshake.
 *
 * Optional and Optional never reject each other: whichever side's want loses
 * the negotiation, the connection simply proceeds without encryption. Required
 * only fails the handshake if the peer does not offer encryption at all;
 * Forbidden only fails it if the peer requires encryption, not merely prefers
 * it, so a Forbidden side can still talk to an Optional one.
 */
enum class EncryptionPolicy : quint8 {
  Optional  = 0, /**< Encrypt if the peer is willing too; otherwise fall back to unencrypted. */
  Required  = 1, /**< This connection must be encrypted; rejected if the peer does not offer it. */
  Forbidden = 2  /**< This connection must never be encrypted; rejected if the peer requires it. */
};

/**
 * @enum CompressionPolicy
 * @brief Local stance on compression for a connection, negotiated the same way as EncryptionPolicy.
 */
enum class CompressionPolicy : quint8 {
  Optional  = 0, /**< Compress if the peer is willing too; otherwise fall back to uncompressed. */
  Required  = 1, /**< This connection must be compressed; rejected if the peer does not offer it. */
  Forbidden = 2  /**< This connection must never be compressed; rejected if the peer requires it. */
};

/**
 * @struct ConnectionSocketConfig
 * @brief Per-connection policy and tuning knobs for ConnectionSocket, supplied by the caller instead of a global settings singleton.
 */
struct ConnectionSocketConfig
{
  EncryptionPolicy encryptionPolicy{ EncryptionPolicy::Required };   /**< Local stance on encryption for this connection: Required, the only one a released build applies (LinkEncryptionRule). */
  CompressionPolicy compressionPolicy{ CompressionPolicy::Optional }; /**< Local stance on compression for this connection. */
  bool useKeepAlive{ true };      /**< Enable QAbstractSocket::KeepAliveOption. */
  bool useLowDelay{ true };       /**< Enable QAbstractSocket::LowDelayOption (disables Nagle's algorithm). */
  QByteArray networkPassword;     /**< Optional pre-shared secret; empty means the Hello travels in the clear. The socket never derives from it: set, it requires helloSeal. */
  QByteArray networkMasterKey;    /**< The master NetworkPasswordKeys::deriveMasterKey() made of networkPassword, when the secret store keeps one: the manager takes the keys from it with no slow step. Empty: it derives from the password. */
  QByteArray listenOnlyMasterKey; /**< The saved network password's kept master while it does not apply (Settings > Office): its datagram key only tells that our own password is heard, never reads, announces or dials. Empty: none. */
  QByteArray runId;               /**< This process's run id (ProcessRunId::value()), sent in every Hello after the static key; empty sends none. A field so a test can give two managers in one process two runs. */
  HelloSeal helloSeal;            /**< The network password's seal for the Hello and a Bye before the handshake, filled by the manager that derived it (NetworkManager, BluetoothManager); valid, the socket seals with it. A password set with no valid seal refuses the link, never falls back to clear. */
  bool isNetworkPasswordUnreadable{ false }; /**< A network password is wanted but the keyring did not give it (locked, access denied) or keeps none: nothing starts and every link is refused, as a password with no seal is -- never the open network an absent password would be. */
  bool isNetworkPasswordMissing{ false };    /**< Of isNetworkPasswordUnreadable, the store keeping none (Core::isNetworkPasswordMissing()): only the cause the window says differs. */

  /** @brief Whether a Hello must be sealed: a password is set, or one is wanted and could not be read. Without a valid helloSeal the link is refused. */
  [[nodiscard]] bool requiresHelloSeal() const noexcept { return !networkPassword.isEmpty() || isNetworkPasswordUnreadable; }
  int tickIntervalConnectionTimeout{ 30 }; /**< Ticks before a connection whose handshake has not completed is dropped, accepted or dialed -- in practice the handshake's bound, since connectTimeoutMsecs ends a connect that gets no answer first. */
  /**
   * How long an outbound dial may stay in HostLookup/Connecting
   * before it is given up as a Timeout (5 s, 3 SYNs on an older
   * Linux, 5 on a current one; 7 s on Windows, where a refusal takes
   * ~4.07 s -- NetworkDefaults::c_connectTimeoutMsecs).
   *
   * **The TCP connect only**: once connected, the handshake keeps its own
   * bound, tickIntervalConnectionTimeout -- a hub answering 300 spokes may
   * legitimately take longer than this to answer a Hello, and a connect
   * that succeeded already proved the prefix is not filtered. Checked by a
   * single-shot timer of its own, not the 1 s tick. Not used by
   * BluetoothConnectionSocket nor the legacy bridge's sockets.
   */
  int connectTimeoutMsecs{ NetworkDefaults::c_connectTimeoutMsecs };
  int pingIdleMsecs{ 5000 };      /**< Milliseconds of real inactivity (no read or substantive write -- sending a Ping itself never counts) after the handshake before a keepalive Ping is (re)sent. */
  int pingRetryIntervalMsecs{ 7000 }; /**< Minimum time between successive Ping retries while still idle; keeps NAT/firewall mappings alive during a long silence, not a reliability mechanism (a lost Ping on TCP means the path is genuinely dead, and a retry would not fare any better). */
  int pongTimeoutMsecs{ 21000 };  /**< Milliseconds of real inactivity (from the same clock as pingIdleMsecs, not from any single Ping) before the connection is treated as dead. */
  int calleePingIdleMsecs{ 7000 }; /**< The accepting side's own threshold: the dialer pings after pingIdleMsecs, the side that accepted only after this, so while the dialer is alive its Ping always arrives first. The fallback when no KeepaliveSchedule names a live one. */
  int maxAdoptedIntervalMsecs{ 60000 }; /**< The slowest peer pace a link adopts from a Pong -- the fallback when no KeepaliveSchedule names a live one. */
  int probeSilenceMsecs{ 2000 };  /**< The probe on send: this much silence after a message the peer is expected to answer sends a Ping at once, and this much again with no answer reports the peer as not responding -- 4-6 s at any N, against the whole pongTimeoutMsecs it would otherwise take to notice. */
  /**
   * The send scheduler's cap: frames are handed from the link's
   * LinkSendQueue to QTcpSocket only while its own buffer holds less than
   * this, so a chat message never waits behind more than this plus one
   * frame of ours. 0 turns the queues off: every frame written at once,
   * as before.
   */
  qint64 linkWriteHighWaterBytes{ 131072 };
  /** The kernel's side of the same cap: TCP_NOTSENT_LOWAT on the socket, where the platform has it (Linux, Android, macOS, iOS); 0 leaves the kernel's own (unlimited on Linux, the send buffer autotuned up to 4 MiB). */
  qint64 linkKernelUnsentLowatBytes{ 32768 };
  /** LinkSendQueue's fairness: while Media and Bulk both wait, one Bulk frame after this many Media bytes. */
  qint64 linkMediaBytesPerBulkFrame{ 262144 };
  /**
   * What may wait in this link's Control and Media queues together, in wire
   * bytes: a frame past it finds a peer that does not read, and the link
   * closes (ConnectionSocket::sendFrame()). Bulk is left out: a transfer's
   * chunks are paced by its own window, refilled only by the peer's acks.
   * 0: no bound.
   */
  qint64 linkQueueMaxBytes{ 32 * 1024 * 1024 };
  qint64 maxMsecsWaitingForIdentity{ NetworkDefaults::c_identityWaitMsecs }; /**< Consumed by Connection, not ConnectionSocket itself: how long a connection may sit handshake-complete but not yet identified before it is closed. */
  qint64 pendingBytesBeforeIdentityMax{ 4 * 1024 * 1024 }; /**< Consumed by the Connection, not the socket: the bytes of messages it holds before the peer's identity is confirmed; past it, a Bye TooMuchBeforeIdentity. Room for the two largest single messages a peer may send that early (a file chunk, an avatar). */
  // Consumed by NetworkManager (SmartHelloRefusals), never by a socket: KeepaliveConfig's four helloRefusal numbers.
  int helloRefusalWindowMsecs{ 600000 }; /**< A host's window of Hellos that do not open, from its first one. */
  int helloRefusalWarnCount{ 10 };       /**< Refusals of one host in its window that warn once and make it insisting; 0 turns both off. */
  int helloRefusalDelayMsecs{ 5000 };    /**< An insisting host's refusal held this long, one handshake at a time; 0 holds nothing. */
  int helloRefusalMaxHosts{ 1024 };      /**< Hosts counted at once. */
  // Consumed by NetworkManager (SmartOtherPasswordHosts), never by a socket: KeepaliveConfig's three otherPassword numbers.
  int otherPasswordConfirmMsecs{ 5000 };  /**< A host counts from a failure this long after its first. */
  int otherPasswordWindowMsecs{ 600000 }; /**< A host leaves after this long with no failure. */
  int otherPasswordMaxHosts{ 256 };       /**< Hosts tracked at once. */
  // Consumed by NetworkManager (SmartLocalNetworkReach), never by a socket: KeepaliveConfig's two localNetworkRefused numbers.
  int localNetworkRefusedRounds{ 3 };     /**< Refused discovery rounds in a row before the state is in force. */
  int localNetworkRefusedMsecs{ 10000 };  /**< ...the first of them at least this long ago. */
  int inboundNotReadyMax{ NetworkDefaults::c_inboundNotReadyMax };          /**< Consumed by NetworkManager: accepted connections not ready for use yet (handshaking or waiting for their identity), from every host together; one more is refused at once. */
  int closeLingerMsecs{ 2000 };   /**< After our Bye, or at any close that leaves bytes unwritten, how long a closing socket waits for the peer's end, its write side shut down and what it reads thrown away (ConnectionSocket::closeConnection()); 0: closed at once, the unwritten bytes dropped. */
  int closeLingerMaxPerHost{ 4 }; /**< Consumed by NetworkManager: sockets lingering so toward one host, at most. */
  int closeLingerMax{ 64 };       /**< Consumed by NetworkManager: sockets lingering so from every host together, at most. */
};

#endif // MM_CONNECTIONSOCKETCONFIG_H
