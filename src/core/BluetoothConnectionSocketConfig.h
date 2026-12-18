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

#ifndef MM_BLUETOOTHCONNECTIONSOCKETCONFIG_H
#define MM_BLUETOOTHCONNECTIONSOCKETCONFIG_H

#include "ConnectionSocketConfig.h"

#include <QByteArray>

#include <functional>

/**
 * @struct BluetoothConnectionSocketConfig
 * @brief Per-connection policy and tuning knobs for BluetoothConnectionSocket, mirroring ConnectionSocketConfig where it still applies.
 *
 * Deliberately not a reuse of ConnectionSocketConfig itself: useKeepAlive/
 * useLowDelay are QAbstractSocket options with no BLE equivalent, and
 * tickIntervalConnectionTimeout's TCP semantics (ticks of an unanswered
 * outbound socket-level connect attempt) don't carry over to a BLE
 * central's own "dialing" state -- that concern belongs to
 * BluetoothDiscoverer, not this transport-agnostic framing layer, so it
 * is deliberately absent here rather than kept unused.
 */
struct BluetoothConnectionSocketConfig
{
  EncryptionPolicy encryptionPolicy{ EncryptionPolicy::Required };   /**< Local stance on encryption for this connection: Required, the only one a released build applies (LinkEncryptionRule). */
  CompressionPolicy compressionPolicy{ CompressionPolicy::Optional }; /**< Local stance on compression for this connection. */
  QByteArray networkPassword;     /**< Optional pre-shared secret; empty means the Hello travels in the clear. The socket never derives from it: set, it requires helloSeal. */
  QByteArray networkMasterKey;    /**< The master NetworkPasswordKeys::deriveMasterKey() made of networkPassword, when the secret store keeps one: the manager takes the keys from it with no slow step. Empty: it derives from the password. */
  QByteArray runId;               /**< This process's run id (ProcessRunId::value()), sent in every Hello after the static key; empty sends none. A field so a test can give two managers in one process two runs. */
  HelloSeal helloSeal;            /**< The network password's seal for the Hello and a Bye before the handshake, filled by the manager that derived it (NetworkManager, BluetoothManager); valid, the socket seals with it. A password set with no valid seal refuses the link, never falls back to clear. */
  bool isNetworkPasswordUnreadable{ false }; /**< A network password is wanted but the keyring did not give it (locked, access denied) or keeps none: nothing starts and every link is refused, as a password with no seal is -- never the open network an absent password would be. */
  bool isNetworkPasswordMissing{ false };    /**< Of isNetworkPasswordUnreadable, the store keeping none: only the cause the window says differs. */

  /** @brief Whether a Hello must be sealed: a password is set, or one is wanted and could not be read. Without a valid helloSeal the link is refused. */
  [[nodiscard]] bool requiresHelloSeal() const noexcept { return !networkPassword.isEmpty() || isNetworkPasswordUnreadable; }
  int pingIdleMsecs{ 5000 };      /**< Milliseconds of real inactivity after the handshake before a keepalive Ping is (re)sent. */
  int pingRetryIntervalMsecs{ 7000 }; /**< Minimum time between successive Ping retries while still idle. */
  int pongTimeoutMsecs{ 21000 };  /**< Milliseconds of real inactivity before the connection is treated as dead. */
  int stalledFrameMsecs{ 10000 }; /**< On an encrypted link after the handshake: a frame begun that gets no new byte for this long is a broken stream (a chunk lost on the air, the next bytes read as a length under the limit), and the connection goes; 0 never. **Below pongTimeoutMsecs**, which ends any silent link: this ends a frame left hanging sooner. From MeshConfig::bluetoothStalledFrameSecs. */
  int probeSilenceMsecs{ 2000 };  /**< The probe on send, exactly as ConnectionSocketConfig's: this much silence after a message the peer owes an answer to sends a Ping, and this much again reports it as not responding. **Its own field, not the network one**: a BLE link is slow enough that this number may well want to differ one day, and nothing here assumes it does not. */
  qint64 maxMsecsWaitingForIdentity{ NetworkDefaults::c_identityWaitMsecs }; /**< Consumed by BluetoothConnection, not this class: how long a connection may sit handshake-complete but not yet identified before it is closed. */
  qint64 pendingBytesBeforeIdentityMax{ 4 * 1024 * 1024 }; /**< Consumed by the Connection, not the socket: the bytes of messages it holds before the peer's identity is confirmed; past it, a Bye TooMuchBeforeIdentity. Room for the two largest single messages a peer may send that early (a file chunk, an avatar). */
  QByteArray peerStaticKey;       /**< The acceptor's pinned static key, given to a dialer that knows whom it dials (a contact): the handshake is then Noise IK, neither key in clear and nothing answered to another key. Empty: Noise XX, a search's. */
  std::function<bool()> answersStrangers; /**< Asked by an acceptor at an XX handshake, which would show its static key to whoever initiated: true while this side searches, or while the person lets everyone find them. **Unset answers**, for a test fixture; BluetoothManager always sets it. */
  std::function<bool( const QByteArray&, quint64 )> answersKey; /**< Asked by an acceptor once an IK message 1 opened, with the dialer's static key and its stamp (0 for none): false and it is not answered, the same Bye as a message that does not open; true records the stamp, so the same message 1 is never answered twice (BluetoothHelloStampGuard). **Unset answers**, for a test fixture; BluetoothManager always sets it. */
  std::function<quint64()> nextHelloStamp; /**< Asked by an IK dialer for its message 1's stamp: a value greater than every one this installation sent before, across its restarts. **Unset stamps 0**, which an acceptor with answersKey set never answers; BluetoothManager always sets it. */
  int maxChunkSize{ 20 };         /**< Bytes per GATT write/notify a Message frame is split into, at least: BluetoothManager raises it to the link's negotiated MTU less the 3-byte ATT header when the link reports one, and caps it at BluetoothDefaults::c_maxWrittenValueLength (BluetoothDefaults::chunkSizeForMtu()). 20 is the default 23-byte MTU's. */
};

#endif // MM_BLUETOOTHCONNECTIONSOCKETCONFIG_H
