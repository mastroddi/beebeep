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

#ifndef MM_X25519UTILS_H
#define MM_X25519UTILS_H

#include <QByteArray>

/**
 * @namespace X25519Utils
 * @brief Raw OpenSSL EVP X25519 primitives, shared by every key-agreement class in this codebase.
 *
 * Extracted out of ConnectionSocketKeyExchange
 * once E2EIdentityKeyExchange needed the exact same key generation/ECDH
 * math, but for a persistent identity keypair instead of a per-connection
 * ephemeral one. Deliberately bare: no hashing, no persistence, no
 * lifetime/reuse policy -- computeSharedSecret() returns the raw ECDH
 * output exactly as OpenSSL derives it, still not uniformly random and
 * still unsafe to use directly as a cipher key. Every caller is
 * responsible for feeding it to a KDF first
 * (ConnectionSocketKeyExchange::generateSessionKey() mixes three into one
 * HKDF, E2EIdentityKeyExchange::computeSharedSecretWith() hashes one with
 * SHA-256) -- keeping that policy decision out of
 * this layer on purpose, the same way the two callers' own key lifetimes
 * (one connection vs. one installation) stay entirely their own concern.
 */
namespace X25519Utils
{

/** @brief A raw X25519 public key's size: what every E2E key on the wire is. */
inline constexpr qsizetype c_publicKeySize = 32;

/**
 * @brief True when key has a raw X25519 public key's size.
 *
 * **The one check for a key a peer reports**: a key of any other size
 * opens and seals nothing, and kept as it came it costs memory (a neighbour
 * could report megabytes per uuid) or, pinned, silences a contact for good.
 */
[[nodiscard]] inline bool isPublicKeySized( const QByteArray& key ) noexcept { return key.size() == c_publicKeySize; }

/**
 * @brief One raw X25519 keypair: 32 raw bytes each, no encoding.
 */
struct Keypair
{
  QByteArray privateKey;
  QByteArray publicKey;
};

/**
 * @brief Generates a fresh, random X25519 keypair.
 * @param out_keypair Filled with both raw 32 byte keys on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool generateKeypair( Keypair& out_keypair );

/**
 * @brief Computes the raw public key of a raw X25519 private key.
 *
 * What checks a stored keypair before it is trusted: a private key of the
 * wrong size, or a public key that is not its own, makes every link fail
 * (ServiceHost refuses to start the network on it).
 * @param private_key A raw 32 byte X25519 private key.
 * @param out_public_key Filled with its raw 32 byte public key on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool publicKeyFromPrivateKey( const QByteArray& private_key, QByteArray& out_public_key );

/**
 * @brief Derives the raw (unhashed) ECDH shared secret between a private key and a peer's public key.
 *
 * Every caller must feed the result to a KDF (HKDF or SHA-256, see the
 * namespace comment) before ever using it as a cipher key -- this
 * function never does that itself.
 *
 * @param private_key This side's raw 32 byte X25519 private key.
 * @param peer_public_key The peer's raw 32 byte X25519 public key.
 * @param out_raw_secret Filled with the raw, unhashed shared secret on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool computeSharedSecret( const QByteArray& private_key, const QByteArray& peer_public_key, QByteArray& out_raw_secret );

} // namespace X25519Utils

#endif // MM_X25519UTILS_H
