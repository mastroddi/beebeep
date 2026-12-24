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


#ifndef MM_HELLOSEAL_H
#define MM_HELLOSEAL_H

#include "AesGcm.h"

#include <QByteArray>

#include <optional>

class NetworkPasswordKeys;

/**
 * @class HelloSeal
 * @brief Seals and opens the frames a link exchanges before its session key exists -- the Hello and a Bye sent before the handshake -- under a network password.
 *
 * Invalid (default-constructed) means no password: those frames go in
 * clear. Valid, it holds NetworkPasswordKeys::helloKey(), and each frame is:
 *
 *   version (1 byte, 1) | salt (16 random bytes) | ciphertext | tag (16 bytes)
 *
 *   key || nonce = HKDF-SHA256( hello key, info "beebeep-hello-v1\0" || sender role || salt, 44 )
 *
 * AES-256-GCM under that key and nonce, the version and the salt as
 * additional data: 33 bytes of overhead.
 *
 * **Nothing in the frame chooses the reader's work**: no iteration count,
 * no algorithm id. A reader that has the password pays one HKDF and one
 * GCM open per frame -- microseconds -- whoever sent it; the one slow
 * derivation happened once, when the keys were made.
 *
 * **A key per frame, not a nonce per frame under one key**: random 96-bit
 * nonces under a single key are safe only to 2^32 frames, a count a
 * long-lived password of a large group would have to keep in mind. With
 * the key and the nonce drawn from a fresh 128-bit salt, each key seals one
 * frame and nothing is left to count.
 *
 * **The sender's role is bound, not sent**: each end knows whether it
 * dialed or accepted, so a Hello reflected back to the node that wrote it
 * fails authentication instead of reaching the handshake.
 *
 * **The version byte only grows**: a later shape appends fields after the
 * salt under a new version. This build opens version 1 only; another
 * version fails like a bad tag, reported apart (a newer BeeBEEP) but
 * never trusted -- the byte is not authenticated until the tag is.
 *
 * **What a refusal sends** (decoy(), versionNotice()): anybody may dial and
 * send any bytes as a Hello, and a refusal sealed under the password would
 * hand that stranger a frame to test guesses against at home. So a frame
 * that does not open is answered with random bytes of a sealed frame's
 * shape and length -- what a peer under another password sees is what it
 * always saw, a frame it cannot open -- and one in a format above ours
 * with our own version alone, in clear: not a secret, and what a newer
 * build needs to write to us in a format we read.
 *
 * **Who holds the key, and for how long**: the bytes are shared with the
 * NetworkPasswordKeys they came from and with every copy (each socket's
 * config holds one) for one start of the transport thread; the last holder
 * to go wipes them. A frame's own key and nonce live only inside seal() or
 * open() and are wiped before it returns.
 */
class HelloSeal
{
public:
  /** Which end of the link wrote a frame. Wire: bound in the per-frame derivation, so the values never change. */
  enum class Role : quint8
  {
    Dialer = 1,
    Acceptor = 2
  };

  /** What open() found. */
  enum class OpenResult
  {
    Opened,         /**< Authentic; the plaintext is set. */
    NoKey,          /**< This seal is invalid (no password). */
    TooShort,       /**< Fewer bytes than the overhead. */
    UnknownVersion, /**< A version byte this build never wrote (0). */
    NewerVersion,   /**< A version byte above this build's -- possibly a newer BeeBEEP, unauthenticated. */
    NotAuthentic,   /**< The tag does not verify: another password, a tampered byte, or the wrong role. */
    NotSealed       /**< A plain Message frame: its first byte is a Message version (100 or above), from a peer with no network password. */
  };

  /**
   * @brief The seal's format, the frame's first byte.
   *
   * **Deliberately kept below Message's frame versions (100 and up), forever**:
   * a peer with no network password sends its Hello in clear, and its first
   * byte, a Message version, is how open() tells it from a seal (NotSealed),
   * where it would otherwise read as a newer seal and send a person to update
   * BeeBEEP instead of to the other device's password.
   */
  static constexpr quint8 c_formatVersion = 1;
  static constexpr int c_saltSize = 16;
  /** Version and salt: the clear header, authenticated as additional data. */
  static constexpr int c_headerSize = 1 + c_saltSize;
  /** What a sealed frame adds to its plaintext. */
  static constexpr int c_overhead = c_headerSize + AesGcm::c_tagSize;
  /** A version notice's size: the version byte alone, shorter than any sealed frame. */
  static constexpr int c_versionNoticeSize = 1;

  /** @brief Constructs the "no password" seal: isValid() is false. */
  HelloSeal() = default;
  /** @brief Constructs the seal of @p keys; invalid when they are. */
  explicit HelloSeal( const NetworkPasswordKeys& keys );
  ~HelloSeal();

  HelloSeal( const HelloSeal& ) = default;
  /** @brief Takes other's key, wiping this one's first when it held the last copy. */
  HelloSeal& operator=( const HelloSeal& other );

  [[nodiscard]] inline bool isValid() const noexcept;

  /**
   * @brief Seals plaintext as written by @p sender.
   * @return The frame (version, salt, ciphertext, tag); empty for an invalid seal or a failure.
   */
  [[nodiscard]] QByteArray seal( Role sender, const QByteArray& plaintext ) const;

  /**
   * @brief Opens a frame @p sender wrote.
   * @param sender The role of the end that wrote the frame -- the other end's, for a frame received.
   * @param sealed The frame's bytes (untrusted: what came from the link).
   * @param out_plaintext Set on Opened only.
   * @return What was found; silent, the caller logs.
   */
  [[nodiscard]] OpenResult open( Role sender, const QByteArray& sealed, QByteArray& out_plaintext ) const;

  /**
   * @brief A frame of seal()'s shape for a plaintext of @p plaintext_size bytes: our version byte, then random bytes.
   *
   * Without the key it cannot be told from a sealed frame, and it opens
   * under no key. What a refusal sends to a peer that has not shown the
   * password.
   */
  [[nodiscard]] static QByteArray decoy( qsizetype plaintext_size );

  /** @brief The answer to a frame sealed in a format above ours: our format version alone, in clear. */
  [[nodiscard]] static QByteArray versionNotice();

  /** @brief The format version a versionNotice() names; empty for any other frame. Unauthenticated. */
  [[nodiscard]] static std::optional<quint8> noticedVersion( const QByteArray& frame ) noexcept;

  /** @brief The other end's role: who wrote the frames this end receives. */
  [[nodiscard]] static constexpr Role peerOf( Role role ) noexcept { return role == Role::Dialer ? Role::Acceptor : Role::Dialer; }

  /** @brief A log line's words for an open() result: a newer format is told apart from a failed tag. */
  [[nodiscard]] static const char* describe( OpenResult result ) noexcept;

private:
  /** Cleanses the key bytes when this is their last holder; a shared copy is left to the last one. */
  void wipe() noexcept;

  QByteArray m_key;
};

// Inline Functions
inline bool HelloSeal::isValid() const noexcept { return !m_key.isEmpty(); }

#endif // MM_HELLOSEAL_H
