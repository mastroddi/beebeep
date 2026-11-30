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


#ifndef MM_CONNECTIONSOCKETKEYEXCHANGE_H
#define MM_CONNECTIONSOCKETKEYEXCHANGE_H

#include <QByteArray>

class LinkStaticKeyInterface;

/**
 * @class ConnectionSocketKeyExchange
 * @brief One link's key agreement: an ephemeral X25519 keypair, mixed with both ends' static keys into a session key bound to the whole handshake.
 *
 * Each instance backs one link (a ConnectionSocket or a
 * BluetoothConnectionSocket) for one handshake: create() once, send
 * publicKey() in this side's Hello with the static public key beside it,
 * then generateSessionKey() once the peer's Hello is in. The result is
 * one AES-256-GCM key per direction, dialerToAcceptorKey() and
 * acceptorToDialerKey() (they never leave the socket, LinkFrameSeal), and
 * linkConfirmationKey() (the key the Identity proof is made with,
 * LinkIdentityProof).
 *
 * **Triple Diffie-Hellman, as in Noise KK/Signal's X3DH**: the IKM is
 * ee || es || se, always in the dialer's order -- ee = DH( e_dialer,
 * e_acceptor ), es = DH( e_dialer, s_acceptor ), se = DH( s_dialer,
 * e_acceptor ) -- each side computing them with the private halves it
 * holds. ee alone was today's handshake (secret against a passive
 * listener, open to a man in the middle); es proves the acceptor holds
 * its static key, se the dialer; with a fresh ephemeral on each side, a
 * stolen static key alone never reads a past link. **No ss term on
 * purpose**: it would add nothing the two mixed terms do not, and it is
 * the term that makes key-compromise impersonation possible.
 *
 * **Both Hellos in the info**: the policy flags, the listen port and the
 * link id travel in the clear. Binding the transcript makes any change to
 * either Hello on the way give the two ends different keys, so the first
 * encrypted frame fails its GCM tag, and the Identity proof fails on an
 * unencrypted link -- the encryption downgrade closes with it.
 * **Deliberately the whole Message frame, not its data**: the frame's
 * version byte and header travel in the clear without a network password,
 * and a header field a later build gives the Hello must be bound as well.
 *
 * **The transcript enters as a hash** (Noise's handshake hash): info =
 * label || SHA-256( 4-byte big-endian length || dialer Hello || length ||
 * acceptor Hello ). The lengths keep a byte from moving across the
 * boundary between the two Hellos, and the hash keeps the info a fixed 56
 * bytes -- OpenSSL's HKDF refuses an info over 32 KiB, and a Hello may
 * carry a later build's trailing fields up to the handshake frame limit.
 */
class ConnectionSocketKeyExchange
{
public:
  /**
   * @brief Which end of the link this side is: the one that dialed, or the one that accepted.
   *
   * Local bookkeeping only (the wire's role byte is LinkIdentityProof's).
   */
  enum class Role
  {
    Dialer,
    Acceptor
  };

  /**
   * @brief The HKDF info label of the session key, with its terminating NUL -- part of the wire format.
   *
   * Changing it changes every link's key: the version in it is the way out
   * if the derivation ever has to change.
   */
  static constexpr char c_sessionKeyLabel[] = "beebeep-link-v1";

  /** @brief The HKDF info label of linkConfirmationKey(), with its terminating NUL -- part of the wire format, like c_sessionKeyLabel. */
  static constexpr char c_linkConfirmationKeyLabel[] = "beebeep-link-confirm-v1";

  /** @brief The HKDF info label of dialerToAcceptorKey(), with its terminating NUL -- part of the wire format, like c_sessionKeyLabel. */
  static constexpr char c_dialerToAcceptorKeyLabel[] = "beebeep-link-dialer-to-acceptor-v1";

  /** @brief The HKDF info label of acceptorToDialerKey(), with its terminating NUL -- part of the wire format, like c_sessionKeyLabel. */
  static constexpr char c_acceptorToDialerKeyLabel[] = "beebeep-link-acceptor-to-dialer-v1";

  ConnectionSocketKeyExchange();
  ~ConnectionSocketKeyExchange();

  ConnectionSocketKeyExchange( const ConnectionSocketKeyExchange& ) = delete;
  ConnectionSocketKeyExchange& operator=( const ConnectionSocketKeyExchange& ) = delete;

  /**
   * @brief Generates a fresh ephemeral X25519 key pair, discarding any previous one and any derived key.
   */
  void create();

  /**
   * @brief Adopts a given ephemeral key pair instead of generating one, discarding any previous one and any derived key.
   *
   * **Only for a known-answer test**: a link's ephemeral key is always
   * create()'s fresh one, and reusing one across links would undo what
   * makes it ephemeral. No socket calls it.
   * @param private_key Raw 32 byte X25519 private key.
   * @param public_key Its raw 32 byte public key.
   * @return False (nothing adopted, the instance left empty) unless both keys are 32 bytes.
   */
  [[nodiscard]] bool createFrom( const QByteArray& private_key, const QByteArray& public_key );

  /**
   * @brief Returns the raw 32 byte ephemeral X25519 public key to send in this side's Hello.
   * @return Public key bytes, or an empty array if create() has not been called.
   */
  [[nodiscard]] inline const QByteArray& publicKey() const noexcept { return m_publicKey; }

  /**
   * @brief Derives the two direction keys and linkConfirmationKey() from the three Diffie-Hellmans and the two Hellos.
   *
   * session key = HKDF-SHA256( ikm = ee || es || se, no salt,
   * info = c_sessionKeyLabel (with its NUL) || transcript hash, 32 bytes ),
   * transcript hash = SHA-256( len || dialer Hello || len || acceptor Hello ),
   * each len 4 bytes big-endian -- this side's role puts the two Hellos in
   * that order, so neither socket ever orders them itself;
   * link confirmation key = HKDF-SHA256( ikm = session key, no salt,
   * info = c_linkConfirmationKeyLabel (with its NUL), 32 bytes ), and each
   * direction's key the same way under its own label. **The session key
   * itself is wiped once the three are made**: a frame is sealed only
   * under its direction's key, so one direction's frame never opens as
   * the other's. Every intermediate secret is wiped before returning.
   *
   * @param role This side's role on the link.
   * @param static_key This installation's static key.
   * @param peer_ephemeral_key The peer's ephemeral public key, from its Hello.
   * @param peer_static_key The peer's static public key, from its Hello.
   * @param local_hello This side's Hello frame, whole, exactly the bytes Message::toByteArray() wrote (before any Hello seal).
   * @param peer_hello The peer's Hello frame, whole, exactly as received (after any Hello seal was opened).
   * @return True if every key was derived; false (all left empty) on a malformed key or a failed Diffie-Hellman.
   */
  [[nodiscard]] bool generateSessionKey( Role role, const LinkStaticKeyInterface& static_key,
                                         const QByteArray& peer_ephemeral_key, const QByteArray& peer_static_key,
                                         const QByteArray& local_hello, const QByteArray& peer_hello );

  /**
   * @brief Returns the 32 byte AES-256-GCM key of the frames the dialer sends.
   * @return Key bytes, or an empty array if generateSessionKey() has not succeeded yet.
   */
  [[nodiscard]] inline const QByteArray& dialerToAcceptorKey() const noexcept { return m_dialerToAcceptorKey; }

  /**
   * @brief Returns the 32 byte AES-256-GCM key of the frames the acceptor sends.
   * @return Key bytes, or an empty array if generateSessionKey() has not succeeded yet.
   */
  [[nodiscard]] inline const QByteArray& acceptorToDialerKey() const noexcept { return m_acceptorToDialerKey; }

  /**
   * @brief Returns the 32 byte key the Identity proof is made and checked with (LinkIdentityProof).
   * @return Key bytes, or an empty array if generateSessionKey() has not succeeded yet.
   */
  [[nodiscard]] inline const QByteArray& linkConfirmationKey() const noexcept { return m_linkConfirmationKey; }

  /**
   * @brief Discards the key pair and every derived key.
   */
  void reset();

private:
  void wipeDerivedKeys() noexcept;

  struct Impl;
  Impl* mp_impl;

  QByteArray m_publicKey;
  QByteArray m_dialerToAcceptorKey;
  QByteArray m_acceptorToDialerKey;
  QByteArray m_linkConfirmationKey;
};

#endif // MM_CONNECTIONSOCKETKEYEXCHANGE_H
