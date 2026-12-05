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
 * @brief What a peer proposes for a connection: its four wishes and what its handshake carries beside its keys.
 *
 * Deliberately transport-agnostic: the TCP handshake's LinkHelloPayload and
 * the Bluetooth one's BluetoothHelloPayload both carry it, each the fields
 * its transport has, and both sockets negotiate it the same way
 * (negotiatePolicyAxis()).
 */
struct HelloIntent
{
  bool wantEncryption = false;
  bool requireEncryption = false;
  bool wantCompression = false;
  bool requireCompression = false;
  quint16 listenPort = 0; /**< This side's own TCP listening port, so the peer can store a genuinely dialable NetworkAddress for it -- 0 for a transport with no such thing (e.g. Bluetooth), never populated in that case. */
  quint64 linkId = 0;     /**< Names this one link on both ends: random and non-zero from the dialer, echoed by the accepting side. 0 over Bluetooth, which has no use for it. */
  QByteArray runId; /**< The sender's ProcessRunId; empty when not carried. Tells a copy of this installation (another run id) from a self-connection (the same one). Encrypted and bound by the handshake, so nobody in between reads or changes it. */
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
 * @return The intent this side's handshake payload carries.
 */
[[nodiscard]] HelloIntent localIntent( EncryptionPolicy encryption_policy, CompressionPolicy compression_policy, quint16 listen_port = 0 );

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
