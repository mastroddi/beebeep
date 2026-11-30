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

#ifndef MM_ED25519UTILS_H
#define MM_ED25519UTILS_H

#include <QByteArray>

/**
 * @namespace Ed25519Utils
 * @brief Raw OpenSSL EVP Ed25519 primitives, this installation's signing seed from its root secret, and the standard Ed25519-to-X25519 conversion.
 *
 * **One identity, two keys bound by arithmetic**: the stored 32-byte root
 * gives the Ed25519 seed (deriveSeed()), and the X25519 E2E key is that
 * seed's standard conversion (x25519PrivateKeyFromSeed(), the public side
 * x25519PublicKeyFromPublicKey(), as libsodium's
 * crypto_sign_ed25519_*_to_curve25519 compute them). Whoever sees both
 * public keys checks they belong together (isIdentityPair()): nobody can
 * pin their own signing key under another person's E2E key, which is
 * public. Nothing is stored but the root.
 *
 * **Deliberately raw**: sign() and verify() take the bytes exactly as they
 * are signed, pure Ed25519 (RFC 8032 5.1), so the RFC's own vectors test
 * them unchanged. The mandatory domain-separation label every signed
 * message carries is added one layer up, by the one class allowed to
 * sign, never here and never by a caller by hand.
 *
 * **Deliberately two QByteArrays, no Keypair struct**: the seed and the
 * public key travel separately (the seed never leaves this installation,
 * the public key is on the wire), so a struct holding both would only be
 * split again at every call site.
 */
namespace Ed25519Utils
{

/** The Ed25519 private key as RFC 8032 defines it (its "secret key"): 32 raw bytes. */
inline constexpr int c_seedSize = 32;
/** The raw Ed25519 public key, as it travels on the wire. */
inline constexpr int c_publicKeySize = 32;
/** A pure Ed25519 signature. */
inline constexpr int c_signatureSize = 64;
/**
 * @brief The HKDF info deriveSeed() uses: its 18 ASCII characters, without the terminating NUL.
 *
 * **Part of the format**: changing it changes every installation's signing
 * key. The version in it is the way out if the derivation ever has to
 * change.
 */
inline constexpr char c_derivationContext[] = "beebeep-signing-v1";

/**
 * @brief Derives this installation's Ed25519 seed from its 32-byte root secret (E2EIdentityKeyExchange::rootSecret()).
 *
 * HKDF (RFC 5869) with SHA-256, extract-and-expand, no salt (a zero-length
 * salt: the input is already a uniformly random 32-byte secret), info =
 * c_derivationContext without its NUL, 32 bytes out.
 *
 * **Depends on the root only, never on the uuid**: nothing but the loss
 * of the root can move the signing key, nor the E2E key derived from it.
 *
 * @param root_secret The 32-byte root secret, exactly as E2EIdentityKeyExchange::rootSecret() holds it.
 * @param out_seed Filled with the 32-byte seed on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool deriveSeed( const QByteArray& root_secret, QByteArray& out_seed );

/**
 * @brief Computes the raw public key of an Ed25519 seed.
 * @param seed A c_seedSize-byte seed.
 * @param out_public_key Filled with the c_publicKeySize-byte public key on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool publicKeyFromSeed( const QByteArray& seed, QByteArray& out_public_key );

/**
 * @brief Signs @p message with pure Ed25519.
 * @param seed A c_seedSize-byte seed.
 * @param message The exact bytes to sign, any length (empty included).
 * @param out_signature Filled with the c_signatureSize-byte signature on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool sign( const QByteArray& seed, const QByteArray& message, QByteArray& out_signature );

/**
 * @brief Verifies a pure Ed25519 signature.
 *
 * **A bad signature is routine data, not an error**: a key or signature of
 * the wrong size, or a signature that does not verify, returns false
 * without a log line -- the caller knows who sent it and logs it. Only an
 * OpenSSL failure unrelated to the input is logged here.
 *
 * @param public_key The signer's c_publicKeySize-byte raw public key.
 * @param message The exact bytes that were signed.
 * @param signature The c_signatureSize-byte signature.
 * @return True only if @p signature is a valid signature of @p message under @p public_key.
 */
[[nodiscard]] bool verify( const QByteArray& public_key, const QByteArray& message, const QByteArray& signature );

/**
 * @brief The X25519 private key of an Ed25519 seed: the first 32 bytes of SHA-512( seed ), the scalar Ed25519 signs with.
 *
 * Unclamped: X25519 clamps on every use (RFC 7748 5), so the clamped and
 * the unclamped forms are the same key.
 * @param seed A c_seedSize-byte seed.
 * @param out_private_key Filled with 32 bytes on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool x25519PrivateKeyFromSeed( const QByteArray& seed, QByteArray& out_private_key );

/**
 * @brief The X25519 public key of an Ed25519 public key: the Montgomery u = (1 + y) / (1 - y) mod 2^255 - 19.
 *
 * **Refuses what no honest key gives**: a y not below the prime, y = 1
 * (no inverse), and a u of small order (0, 1, -1 and the two points of
 * order 8), whose shared secret is predictable. A bad key is routine
 * data: false without a log line.
 * @param public_key A c_publicKeySize-byte Ed25519 public key, as it travels.
 * @param out_x25519_public_key Filled with 32 bytes, little-endian, on success; left untouched on failure.
 * @return True on success.
 */
[[nodiscard]] bool x25519PublicKeyFromPublicKey( const QByteArray& public_key, QByteArray& out_x25519_public_key );

/**
 * @brief Whether an E2E (X25519) public key and a signing (Ed25519) public key are one identity's: the first is the second's conversion.
 *
 * The one check of the pair, wherever the two keys arrive together or a
 * signing key is pinned beside an E2E key.
 */
[[nodiscard]] bool isIdentityPair( const QByteArray& e2e_public_key, const QByteArray& signing_public_key );

} // namespace Ed25519Utils

#endif // MM_ED25519UTILS_H
