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
#ifndef MM_LINKHANDSHAKE_H
#define MM_LINKHANDSHAKE_H

#include "LinkHelloPayload.h"
#include "NoiseHandshake.h"

#include <QByteArray>

class LinkStaticKeyInterface;

/**
 * @class LinkHandshake
 * @brief A TCP link's handshake, Noise XX in three Hello frames: what each frame holds, and the keys at its end.
 *
 *     dialer   -> e                 payload in clear: the wishes, the link id
 *     acceptor -> e, ee, s, es      payload encrypted: the wishes, the link id echoed, its run id
 *     dialer   -> s, se             payload encrypted: the wishes, its listen port, its run id
 *
 * Each frame is a Message of type Hello whose data is a HandshakeFrame
 * (format | pattern | message index | Noise message); the Message's own
 * header is mixed into the handshake hash before each message, on both
 * sides, as on Bluetooth. The prologue is c_prologueLabel (with its NUL)
 * and the pattern byte. At the end, finish() gives NoiseHandshake's two
 * transport keys and the Identity proof's key (LinkConfirmationKey under
 * c_confirmationLabel).
 *
 * **No static key in clear, and the dialer's only after the acceptor
 * proved its own**: XX encrypts the acceptor's under the key after ee and
 * the dialer's under the key after ee and es. **The network password's seal
 * is the socket's**: this class sees frames as they are before HelloSeal
 * and after it opened them. **Deliberately pure**: no socket, no timer; the
 * socket asks, sends and refuses, and a known-answer test drives the same
 * code with fixed keys.
 */
class LinkHandshake
{
public:
  /** @brief The prologue's label, with its NUL: the TCP handshake's version. */
  static constexpr char c_prologueLabel[] = "beebeep-tcp-hello-v1";
  /** @brief The Identity proof key's label, with its NUL. */
  static constexpr char c_confirmationLabel[] = "beebeep-tcp-confirm-v1";

  /** @brief Why readMessage() refused a frame. */
  enum class Refusal
  {
    None,
    Malformed,       /**< Not a Hello, not a handshake frame of ours, or its payload does not decode. */
    OutOfTurn,       /**< Another pattern, another index, or not the peer's turn. */
    DoesNotOpen      /**< A key or the payload did not open: changed on the way, or the keys disagree. */
  };

  /**
   * @param is_dialer The side that connected: Noise's initiator.
   * @param static_key This installation's static key; must outlive the handshake.
   */
  LinkHandshake( bool is_dialer, const LinkStaticKeyInterface& static_key );
  ~LinkHandshake();
  LinkHandshake( const LinkHandshake& ) = delete;
  LinkHandshake& operator=( const LinkHandshake& ) = delete;

  /** @brief The prologue both sides bind: c_prologueLabel with its NUL, then the pattern byte. */
  [[nodiscard]] static QByteArray prologue();

  /** @brief Uses this ephemeral key pair instead of a fresh one, for a known-answer test only. */
  [[nodiscard]] bool setEphemeralForTesting( const QByteArray& private_key, const QByteArray& public_key );

  /**
   * @brief This side's next message, as the whole Hello frame (before any seal).
   * @return Empty, and the handshake failed, when it is not this side's turn or a step failed.
   */
  [[nodiscard]] QByteArray writeMessage( const LinkHelloPayload& payload );

  /**
   * @brief Reads the peer's next message.
   * @param hello_frame The whole Message frame as it arrived (after any seal opened it): its header is bound.
   * @param refusal Why it was refused; None when read.
   * @return The peer's payload.
   */
  [[nodiscard]] LinkHelloPayload readMessage( const QByteArray& hello_frame, Refusal* refusal );

  [[nodiscard]] inline bool isMyTurn() const noexcept;
  [[nodiscard]] inline bool isComplete() const noexcept;
  /** @brief The 1-based index of the next message, written or read. */
  [[nodiscard]] inline int nextMessageIndex() const noexcept;

  /** @brief The peer's static key, once its message carrying it was read. */
  [[nodiscard]] inline const QByteArray& remoteStaticKey() const noexcept;
  /** @brief The handshake hash h; the final one once finish() ran. */
  [[nodiscard]] inline const QByteArray& handshakeHash() const noexcept;

  /**
   * @brief Once complete: the two transport keys and the Identity proof's key; every handshake secret wiped after.
   * @return False before completion, after a failure or when a derivation fails.
   */
  [[nodiscard]] bool finish( QByteArray& dialer_to_acceptor, QByteArray& acceptor_to_dialer, QByteArray& confirmation_key );

private:
  NoiseHandshake m_noise;
};

// Inline Functions
inline bool LinkHandshake::isMyTurn() const noexcept { return m_noise.isMyTurn(); }
inline bool LinkHandshake::isComplete() const noexcept { return m_noise.isComplete(); }
inline int LinkHandshake::nextMessageIndex() const noexcept { return m_noise.nextMessageIndex(); }
inline const QByteArray& LinkHandshake::remoteStaticKey() const noexcept { return m_noise.remoteStaticKey(); }
inline const QByteArray& LinkHandshake::handshakeHash() const noexcept { return m_noise.handshakeHash(); }

#endif // MM_LINKHANDSHAKE_H
