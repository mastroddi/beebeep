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


#ifndef MM_NOISEHANDSHAKE_H
#define MM_NOISEHANDSHAKE_H

#include "NoisePattern.h"
#include "NoiseSymmetricState.h"

#include <QByteArray>
#include <QList>

class LinkStaticKeyInterface;

/**
 * @class NoiseHandshake
 * @brief The Noise Protocol Framework's HandshakeState (rev. 34, section 5.3) for Noise_IK_25519_AESGCM_SHA256 and Noise_XX_25519_AESGCM_SHA256.
 *
 *     IK:  <- s
 *          ...
 *          -> e, es, s, ss
 *          <- e, ee, se
 *
 *     XX:  -> e
 *          <- e, ee, s, es
 *          -> s, se
 *
 * The caller alternates writeMessage() and readMessage() as its role's
 * turn says (isMyTurn()); after the last message isComplete() and split()
 * gives the two transport keys. Any failure ends the handshake for good
 * (isFailed()), every secret wiped.
 *
 * **Deliberately two patterns, not a Noise library**: no PSK modifier, no
 * fallback, no other DH, cipher or hash. **Deliberately the static key
 * through LinkStaticKeyInterface**: its private half never leaves it; only
 * the ephemeral one lives here, from X25519Utils, wiped at the end.
 *
 * **Sizes are checked before any Diffie-Hellman**: a message read must be
 * exactly long enough for its tokens and a payload's tag, and never past
 * c_maxMessageSize (Noise's 65535).
 */
class NoiseHandshake
{
public:
  /** @brief Noise's largest message, the handshake's included. */
  static constexpr qsizetype c_maxMessageSize = 65535;

  /** @brief A Diffie-Hellman public key's size, X25519's. */
  static constexpr qsizetype c_keySize = 32;

  /**
   * @brief Starts a handshake (Initialize()): the protocol name, then the prologue, then the pre-message.
   * @param pattern IK or XX.
   * @param is_initiator The side that writes the first message.
   * @param prologue Bound into the handshake hash before anything else: both sides must give the same bytes.
   * @param static_key This side's static key; it must outlive the handshake.
   * @param remote_static_key IK's pre-message: the responder's static public key, given to the initiator only; empty otherwise.
   */
  NoiseHandshake( NoisePattern pattern, bool is_initiator, const QByteArray& prologue, const LinkStaticKeyInterface& static_key,
                  const QByteArray& remote_static_key = QByteArray() );
  ~NoiseHandshake();
  NoiseHandshake( const NoiseHandshake& ) = delete;
  NoiseHandshake& operator=( const NoiseHandshake& ) = delete;

  /** @brief The protocol name this pattern is, as hashed at the start. */
  [[nodiscard]] static QByteArray protocolName( NoisePattern pattern );

  /**
   * @brief Uses this ephemeral key pair instead of a fresh one, for a known-answer test only: no link calls it.
   * @return False unless both are 32 bytes and the first message is not written yet.
   */
  [[nodiscard]] bool setEphemeralForTesting( const QByteArray& private_key, const QByteArray& public_key );

  /**
   * @brief WriteMessage(): the next message, payload encrypted where the pattern has a key.
   * @return The message; empty, and the handshake failed, when it is not this side's turn or a step failed.
   */
  [[nodiscard]] QByteArray writeMessage( const QByteArray& payload );

  /**
   * @brief ReadMessage(): the peer's next message.
   * @param message The peer's message as received, untrusted: its pattern's keys, then the payload.
   * @param ok False when it is not the peer's turn, the message has the wrong size, or a key or the payload does not open; the handshake has then failed.
   * @return The payload.
   */
  [[nodiscard]] QByteArray readMessage( const QByteArray& message, bool* ok );

  /** @brief Whether the next message is this side's to write. */
  [[nodiscard]] bool isMyTurn() const noexcept;

  /** @brief The 1-based index of the next message, written or read. */
  [[nodiscard]] inline int nextMessageIndex() const noexcept;

  [[nodiscard]] inline bool isComplete() const noexcept;
  [[nodiscard]] inline bool isFailed() const noexcept;
  [[nodiscard]] inline NoisePattern pattern() const noexcept;

  /** @brief The peer's static public key, once the handshake has read it (or IK's pre-message gave it). */
  [[nodiscard]] inline const QByteArray& remoteStaticKey() const noexcept;

  /** @brief The peer's ephemeral public key, once read. */
  [[nodiscard]] inline const QByteArray& remoteEphemeralKey() const noexcept;

  /** @brief This side's ephemeral public key, once made. */
  [[nodiscard]] inline const QByteArray& localEphemeralKey() const noexcept;

  /** @brief The handshake hash h: once complete, a channel binding both sides share. */
  [[nodiscard]] inline const QByteArray& handshakeHash() const noexcept;

  /** @brief MixHash() of data outside any message, both sides in the same order: what binds a frame's own header. */
  void mixHash( const QByteArray& data );

  /**
   * @brief Split(): the transport keys, initiator to responder first; only once complete. Every handshake secret is wiped after.
   * @return False before completion or after a failure.
   */
  [[nodiscard]] bool split( QByteArray& initiator_to_responder, QByteArray& responder_to_initiator );

  /** @brief Whether every secret of the handshake is gone: ck, the cipher key and the ephemeral private key (what a test can see). */
  [[nodiscard]] bool isWiped() const noexcept;

private:
  enum class Token
  {
    E,
    S,
    EE,
    ES,
    SE,
    SS
  };

  [[nodiscard]] QList<Token> tokensOf( int message_index ) const;
  [[nodiscard]] int messageCount() const noexcept;
  [[nodiscard]] bool initiatorWrites( int message_index ) const noexcept;
  [[nodiscard]] qsizetype expectedSize( const QList<Token>& tokens, qsizetype payload_size ) const noexcept;
  [[nodiscard]] bool mixDh( Token token );
  void fail();
  void wipeEphemeral() noexcept;

  NoisePattern m_pattern;
  bool m_isInitiator;
  const LinkStaticKeyInterface& m_staticKey;
  NoiseSymmetricState m_symmetric;
  QByteArray m_ephemeralPrivate;
  QByteArray m_ephemeralPublic;
  QByteArray m_remoteStatic;
  QByteArray m_remoteEphemeral;
  QByteArray m_finalHash;
  int m_nextMessage{ 1 };
  bool m_isFailed{ false };
  bool m_isSplit{ false };
};

// Inline Functions
inline int NoiseHandshake::nextMessageIndex() const noexcept { return m_nextMessage; }
inline bool NoiseHandshake::isComplete() const noexcept { return !m_isFailed && m_nextMessage > messageCount(); }
inline bool NoiseHandshake::isFailed() const noexcept { return m_isFailed; }
inline NoisePattern NoiseHandshake::pattern() const noexcept { return m_pattern; }
inline const QByteArray& NoiseHandshake::remoteStaticKey() const noexcept { return m_remoteStatic; }
inline const QByteArray& NoiseHandshake::remoteEphemeralKey() const noexcept { return m_remoteEphemeral; }
inline const QByteArray& NoiseHandshake::localEphemeralKey() const noexcept { return m_ephemeralPublic; }
inline const QByteArray& NoiseHandshake::handshakeHash() const noexcept { return m_isSplit ? m_finalHash : m_symmetric.handshakeHash(); }

#endif // MM_NOISEHANDSHAKE_H
