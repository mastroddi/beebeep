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

#ifndef MM_SIGNINGIDENTITY_H
#define MM_SIGNINGIDENTITY_H

#include <QByteArray>

#include <cstddef>

class E2EIdentityKeyExchange;

/**
 * @brief This installation's Ed25519 signing identity, derived from the identity's root: the one thing that signs -- or a random session pair that names nobody.
 *
 * Built once by Core::initializeLocalUser() from E2EIdentityKeyExchange's
 * root (Ed25519Utils::deriveSeed()) and **never persisted**: it is
 * recomputed from the stored root at every start. The E2E key is this
 * seed's X25519 conversion, so the two public keys are one identity's by
 * arithmetic (Ed25519Utils::isIdentityPair()).
 *
 * fresh() makes the other kind: a random pair, linked to no identity, for
 * what is signed to whoever hears it (a person's public beep over
 * Bluetooth) and thrown away at its rotation.
 *
 * **Every signature carries a label**: sign() signs `label || NUL || bytes`,
 * and verify() prepends the same label before checking. The label is never
 * on the wire; it keeps a binding, an Announce, a beep and an identity card
 * from ever being the same signed byte string. Each label is a named
 * constant in SigningLabels.h and nowhere else, and ends with its NUL (a NUL
 * cannot occur inside an ASCII label, so no label is a prefix of another).
 *
 * **Deliberately an array-reference label parameter**: `const char (&)[N]`
 * gives the helper the constant's full size, NUL included, so the
 * terminator cannot be lost to a strlen() or a QByteArray( const char* ),
 * and a plain `const char*` does not compile.
 */
class SigningIdentity
{
public:
  SigningIdentity() = default;
  ~SigningIdentity();

  SigningIdentity( const SigningIdentity& ) = delete;
  SigningIdentity& operator=( const SigningIdentity& ) = delete;
  SigningIdentity( SigningIdentity&& ) noexcept = default;
  SigningIdentity& operator=( SigningIdentity&& ) = delete; // would drop the old seed without wiping it; nothing needs it

  /**
   * @brief Derives the signing identity of an E2E identity.
   * @param e2e_identity This installation's E2E identity keypair.
   * @param ok Set to whether the derivation succeeded, when not null.
   * @return The signing identity, or an invalid one (isValid() false) on failure.
   */
  [[nodiscard]] static SigningIdentity fromE2EIdentity( const E2EIdentityKeyExchange& e2e_identity, bool* ok = nullptr );

  /**
   * @brief Makes a random signing pair: a session key, linked to no identity and never persisted.
   * @param ok Set to whether it succeeded, when not null.
   * @return The pair, or an invalid one (isValid() false) on failure.
   */
  [[nodiscard]] static SigningIdentity fresh( bool* ok = nullptr );

  /**
   * @brief Makes the signing pair of a raw 32-byte Ed25519 seed: a key whose seed is kept elsewhere (a Debug build's test announcer).
   * @param seed The seed; any other size gives an invalid pair.
   * @param ok Set to whether it succeeded, when not null.
   * @return The pair, or an invalid one (isValid() false) on failure.
   */
  [[nodiscard]] static SigningIdentity fromSeed( const QByteArray& seed, bool* ok = nullptr );

  [[nodiscard]] inline bool isValid() const noexcept { return !m_seed.isEmpty(); }

  /**
   * @brief Returns the raw 32-byte Ed25519 public key -- safe to send to anyone; empty when invalid.
   */
  [[nodiscard]] inline const QByteArray& publicKey() const noexcept { return m_publicKey; }

  /**
   * @brief Signs @p bytes under @p label.
   * @param label A SigningLabels constant.
   * @param bytes The payload, any length.
   * @param out_signature Filled with the 64-byte signature on success; left untouched on failure.
   * @return True on success; false for an invalid identity.
   */
  template<std::size_t N>
  [[nodiscard]] bool sign( const char ( &label )[N], const QByteArray& bytes, QByteArray& out_signature ) const
  {
    return signLabelled( labelled( label, bytes ), out_signature );
  }

  /**
   * @brief Verifies a signature made by sign() with the same @p label.
   *
   * Silent on a bad signature or a malformed key: it is peer data, and the
   * caller, who knows the peer, logs it.
   *
   * @param public_key The signer's raw 32-byte Ed25519 public key.
   * @param label The SigningLabels constant the signer used.
   * @param bytes The payload as received.
   * @param signature The 64-byte signature as received.
   * @return True only for a valid signature of @p label and @p bytes under @p public_key.
   */
  template<std::size_t N>
  [[nodiscard]] static bool verify( const QByteArray& public_key, const char ( &label )[N], const QByteArray& bytes, const QByteArray& signature )
  {
    return verifyLabelled( public_key, labelled( label, bytes ), signature );
  }

private:
  /** The one place a signed label is built: sizeof( label ) keeps its terminating NUL. */
  template<std::size_t N>
  [[nodiscard]] static QByteArray labelled( const char ( &label )[N], const QByteArray& bytes )
  {
    static_assert( N >= 2, "a signing label is at least one character and its NUL" );
    QByteArray signed_bytes( label, static_cast<qsizetype>( sizeof( label ) ) );
    signed_bytes.append( bytes );
    return signed_bytes;
  }

  [[nodiscard]] bool signLabelled( const QByteArray& signed_bytes, QByteArray& out_signature ) const;
  [[nodiscard]] static bool verifyLabelled( const QByteArray& public_key, const QByteArray& signed_bytes, const QByteArray& signature );

  QByteArray m_seed;
  QByteArray m_publicKey;
};

#endif // MM_SIGNINGIDENTITY_H
