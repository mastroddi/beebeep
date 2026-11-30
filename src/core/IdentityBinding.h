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


#ifndef MM_IDENTITYBINDING_H
#define MM_IDENTITYBINDING_H

#include <QByteArray>
#include <QUuid>

class SigningIdentity;

/**
 * @brief The binding of a signing key to its owner's uuid and E2E key.
 *
 * The signed bytes are built in one place, bindingBytes(): the uuid in RFC
 * 4122 order (16 bytes), the raw X25519 E2E public key (32), the raw
 * Ed25519 signing public key (32), signed under SigningLabels::c_binding.
 *
 * **What a binding proves, and what it does not**: that whoever sent it
 * holds the signing private key and chose this uuid. The two keys belong
 * together by arithmetic (the E2E key is the signing key's conversion,
 * Ed25519Utils::isIdentityPair(), checked beside it); what the binding
 * still adds is the uuid, signed by the key's holder -- the arithmetic
 * says nothing about a uuid. **Deliberately kept**: dropping it would
 * change the identity payload's format for no gain.
 * Accepted only over a link whose handshake proved the pinned E2E key,
 * never from gossip or a relay.
 */
namespace IdentityBinding
{

/** @brief The signed bytes: uuid (RFC 4122, 16) || e2e_public_key || signing_public_key. */
[[nodiscard]] QByteArray bindingBytes( const QUuid& uuid, const QByteArray& e2e_public_key, const QByteArray& signing_public_key );

/**
 * @brief Signs the binding of signing_identity's own key to uuid and e2e_public_key.
 * @param signing_identity The local node's signing identity.
 * @param uuid The local node's uuid.
 * @param e2e_public_key The local node's end-to-end public key.
 * @param out_signature Filled with the 64-byte signature on success, left untouched on failure.
 * @return False for an invalid signing identity.
 */
[[nodiscard]] bool sign( const SigningIdentity& signing_identity, const QUuid& uuid, const QByteArray& e2e_public_key, QByteArray& out_signature );

/** @brief True only when signature is signing_public_key's binding of itself to uuid and e2e_public_key. Silent on failure: the caller, who knows the peer, logs it. */
[[nodiscard]] bool verify( const QUuid& uuid, const QByteArray& e2e_public_key, const QByteArray& signing_public_key, const QByteArray& signature );

} // namespace IdentityBinding

#endif // MM_IDENTITYBINDING_H
