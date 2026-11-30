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

#ifndef MM_HELLOPAYLOAD_H
#define MM_HELLOPAYLOAD_H

#include "ConnectionSocketConfig.h"

#include <QByteArray>

/**
 * @struct HelloIntent
 * @brief What a peer is proposing for a connection, decoded from (or about to be packed into) a Hello payload.
 *
 * Deliberately transport-agnostic: shared verbatim by ConnectionSocket (TCP)
 * and BluetoothConnectionSocket (BLE) so the two carriers produce and accept
 * byte-identical Hello payloads, rather than each maintaining its own copy
 * that could silently drift apart. This kind of per-message-kind pack/unpack
 * helper may eventually move into a full Protocol class; this extraction is
 * scoped to just what two transports need today, not that larger class.
 */
struct HelloIntent
{
  bool wantEncryption = false;
  bool requireEncryption = false;
  bool wantCompression = false;
  bool requireCompression = false;
  quint16 listenPort = 0; /**< This side's own TCP listening port, so the peer can store a genuinely dialable NetworkAddress for it -- 0 for a transport with no such thing (e.g. Bluetooth), never populated in that case. */
  quint64 linkId = 0;     /**< Names this one link on both ends: random and non-zero from the dialer, echoed by the accepting side. 0 over Bluetooth, which has no use for it. */
  bool opensHandshake = false; /**< This Hello opens the handshake rather than answers one: set by the Bluetooth socket's dialer, so two Hellos crossing on one link are told from a Hello and its answer. Never set over TCP, whose dialer is the side that connected. */
  QByteArray runId; /**< The sender's ProcessRunId, appended after the static key; empty from a build before it. Tells a copy of this installation (another run id) from a self-connection (the same one). Inside the handshake's transcript, so nobody in between changes it. */
};

/**
 * @brief Derives this side's HelloIntent from its own encryption/compression policy.
 *
 * Takes the two policy enums directly rather than a whole
 * ConnectionSocketConfig, since that is genuinely all a HelloIntent
 * depends on -- letting BluetoothConnectionSocketConfig (which shares
 * these same two enum types but is otherwise a distinct struct) call this
 * just as directly as ConnectionSocketConfig does.
 * @param encryption_policy Local stance on encryption for the connection.
 * @param compression_policy Local stance on compression for the connection.
 * @param listen_port This side's own TCP listening port, or 0 for a transport with no dialable address (e.g. Bluetooth).
 * @return The intent to pack into this side's own Hello payload.
 */
[[nodiscard]] HelloIntent localIntent( EncryptionPolicy encryption_policy, CompressionPolicy compression_policy, quint16 listen_port = 0 );

/**
 * @brief Packs a HelloIntent, this side's ephemeral X25519 public key and its static one into a Hello payload.
 * @param intent This side's own proposal.
 * @param public_key Raw 32 byte ephemeral X25519 public key (ConnectionSocketKeyExchange::publicKey()).
 * @param static_public_key Raw 32 byte static X25519 public key (LinkStaticKeyInterface::publicKey()), appended last.
 * @return Serialized payload, ready to wrap in a Message::Type::Hello.
 */
[[nodiscard]] QByteArray packHello( const HelloIntent& intent, const QByteArray& public_key, const QByteArray& static_public_key );

/**
 * @brief Unpacks a Hello payload back into the peer's HelloIntent and its two public keys.
 *
 * Every field is required: a payload missing the link id or the static
 * key fails, like any truncated one. After the static key the run id is
 * read when present (HelloIntent::runId; a Hello without it reads as an
 * empty one, a cut one fails), and trailing bytes after it are ignored (a
 * later build's appended field). **A run id of any other length than
 * ProcessRunId::c_size reads as none**, the Hello of a build before it,
 * never a failure: a later build wanting a longer one appends a new field
 * and keeps sending this one as it is.
 *
 * **No version byte, and no downgrade path**: the Hello is pre-session,
 * inside a frame that already carries its own version (100, which does
 * not move for this: it moves only for a field appended after the
 * timestamp). A development build older than the static key reads a new
 * Hello, ignores the tail and completes its own ephemeral-only
 * handshake -- but this build never completes one with it: its Hello has
 * no static key, so it fails this parse and gets a Bye. A man in the
 * middle stripping or replacing the key gets the same: a Hello without
 * it does not parse, and one with another key gives the two ends
 * different transcript-bound keys (ConnectionSocketKeyExchange), so the
 * link dies at its first encrypted frame or at the Identity proof. There
 * is no way to talk to this build without a static key.
 *
 * @param payload Raw Hello payload bytes (a decoded Message::Type::Hello's data()).
 * @param intent Filled in with the peer's proposal on success.
 * @param public_key Filled in with the peer's ephemeral public key on success (its size is the caller's to check).
 * @param static_public_key Filled in with the peer's static public key on success (likewise).
 * @return True if the payload parsed successfully.
 */
[[nodiscard]] bool unpackHello( const QByteArray& payload, HelloIntent& intent, QByteArray& public_key, QByteArray& static_public_key );

/**
 * @brief Resolves one policy axis (encryption or compression) against the peer's proposal for the same axis.
 *
 * Optional (local_forbidden=false, local_required=false) never rejects: the
 * effective value is just the AND of both sides' wants. Required rejects a
 * peer that does not offer the feature at all. Forbidden rejects a peer that
 * requires the feature, but not one that merely prefers it, so a Forbidden
 * side can still connect to an Optional one.
 *
 * @param local_forbidden This side's policy is Forbidden for this axis.
 * @param local_required This side's policy is Required for this axis.
 * @param peer_wants The peer's HelloIntent wants this axis enabled.
 * @param peer_requires The peer's HelloIntent requires this axis enabled.
 * @param effective_value Filled in with the negotiated outcome on success.
 * @return False if the two stances are incompatible; the caller must then abort the connection.
 */
[[nodiscard]] bool negotiatePolicyAxis( bool local_forbidden, bool local_required,
                                        bool peer_wants, bool peer_requires,
                                        bool& effective_value );

#endif // MM_HELLOPAYLOAD_H
