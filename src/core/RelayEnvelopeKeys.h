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
#ifndef MM_RELAYENVELOPEKEYS_H
#define MM_RELAYENVELOPEKEYS_H

#include <QByteArray>

class E2EIdentityKeyExchange;

/**
 * @class RelayEnvelopeKeys
 * @brief The key a relay envelope is sealed with: one per direction between two pinned E2E identities.
 *
 * `K( A->B ) = HKDF-SHA256( X25519( A, B ), info = "beebeep-relay-envelope-v1\0" || pub_A || pub_B )`.
 * The origin seals with its own public key first, the final recipient opens
 * with the origin's first: both derive the same key for one direction, and
 * the other direction's key is another.
 *
 * **Deliberately directional**: the earlier SHA-256 of the raw secret was the
 * same both ways, so a relay could turn B's envelope to A round into "from A
 * to B" and B opened it as A's (a false native proof). With a key per
 * direction, and the envelope's header in the seal's associated data
 * (RelayEnvelopePayload::associatedData()), neither the direction nor the
 * header can be rewritten. **A label of its own**, as CompactPairKeys': a key
 * made for one purpose is never valid for another.
 *
 * The returned key is the caller's to wipe.
 */
class RelayEnvelopeKeys
{
public:
  RelayEnvelopeKeys() = delete;

  /**
   * @brief K( local -> recipient ): what this side seals an envelope to recipient_public_key with.
   * @return 32 bytes; empty on failure (a key of the wrong size, a low-order point).
   */
  [[nodiscard]] static QByteArray sealKeyTo( const E2EIdentityKeyExchange& local_identity, const QByteArray& recipient_public_key );

  /**
   * @brief K( origin -> local ): what this side opens an envelope from origin_public_key with.
   * @return 32 bytes; empty on failure.
   */
  [[nodiscard]] static QByteArray openKeyFrom( const E2EIdentityKeyExchange& local_identity, const QByteArray& origin_public_key );

private:
  /** @brief HKDF of the raw X25519 between the two, its info the label then sender_key then recipient_key. */
  [[nodiscard]] static QByteArray derive( const E2EIdentityKeyExchange& local_identity, const QByteArray& peer_public_key,
                                          const QByteArray& sender_key, const QByteArray& recipient_key );
};

#endif // MM_RELAYENVELOPEKEYS_H
