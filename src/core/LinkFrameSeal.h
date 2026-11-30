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

#ifndef MM_LINKFRAMESEAL_H
#define MM_LINKFRAMESEAL_H

#include "SmartFrameCompression.h"

#include <QByteArray>

/**
 * @class LinkFrameSeal
 * @brief A link's frames after its handshake, sealed and opened in one place: packed (FrameCompression) when the Hellos agreed compression, then encrypted with this direction's key and counter when they agreed encryption.
 *
 * Owned by each socket, TCP and Bluetooth alike, and started once the
 * handshake has its keys; every frame the socket writes after it -- the
 * send path and the Bye -- goes through pack() then encrypt(), every frame
 * it reads through open(). **A compressed link carries the encoding byte
 * on every frame**, deflated or not; an uncompressed one carries the bytes
 * alone.
 *
 * **An encrypted frame is format(1) | ciphertext | tag(16)**, AES-256-GCM
 * under the key of its direction (dialer to acceptor, acceptor to dialer),
 * the format byte its associated data. **The nonce is a counter, never
 * sent**: 4 zero bytes and the frame's 64-bit number in big-endian, each
 * direction counting from 0. TCP and the Bluetooth link deliver frames
 * whole, once and in order, so the receiver knows the next number; a
 * replayed, reordered, dropped, injected or reflected frame (one sealed
 * under the other direction's key) fails its tag, and the link closes.
 *
 * **Deliberately two steps on the send side**: pack() is order-free, and a
 * socket may queue its result by priority; encrypt() takes the next number,
 * so it is called in write order, just before the bytes go out. seal() is
 * both, for a socket that writes at once.
 */
class LinkFrameSeal
{
public:
  /** @brief Why open() gave nothing back. Local only, never on the wire. */
  enum class Failure : quint8
  {
    None = 0,           /**< Opened. */
    Authentication = 1, /**< The encryption's tag did not verify: a tamperer, a replay or a desync, the link is done. */
    Unpack = 2          /**< An encoding this build does not read, or a stream past the bound or broken: that frame alone. */
  };

  /**
   * @brief The format byte of an encrypted frame -- part of the wire format.
   *
   * **Deliberately neither 2 nor 3**, the keyed blobs' formats
   * (SecurityManager), which an encrypted frame was before its counter.
   */
  static constexpr quint8 c_frameFormatVersion = 4;

  /** @brief Bytes encryption adds to a packed frame: the format byte and the tag. */
  static constexpr int c_encryptionOverhead = 1 + 16;

  /** @brief Frames a direction may seal or open: the link closes at the limit rather than reuse a nonce. A guard, out of reach in practice. */
  static constexpr quint64 c_maxFramesPerDirection = quint64( 1 ) << 48;

  /** @brief A seal for a link not yet started: every call refuses until start(). */
  LinkFrameSeal() = default;
  ~LinkFrameSeal();

  LinkFrameSeal( const LinkFrameSeal& ) = delete;
  LinkFrameSeal& operator=( const LinkFrameSeal& ) = delete;

  /**
   * @brief Starts sealing what the handshake agreed, both counters at 0.
   *
   * The keys are copied byte for byte, never shared with the caller's
   * arrays, so stop() wipes the only copies this seal holds.
   * @param compressed The Hellos agreed compression.
   * @param encrypted The Hellos agreed encryption.
   * @param send_key This side's sending direction's key (32 bytes); used only when encrypted.
   * @param receive_key The peer's sending direction's key (32 bytes); used only when encrypted.
   */
  void start( bool compressed, bool encrypted, const QByteArray& send_key, const QByteArray& receive_key );

  /** @brief Wipes both keys: the link is closing. */
  void stop();

  /** @brief Bytes encrypt() adds to what pack() gave: c_encryptionOverhead on an encrypted link, 0 otherwise. */
  [[nodiscard]] int encryptionOverhead() const noexcept;

  /**
   * @brief A Message's bytes, packed as the link agreed but not yet encrypted; the order of these calls does not matter.
   *
   * **Deliberately refuses bytes past FrameLimits::c_maxUncompressedBytes**,
   * compressed link or not: every reader stops inflating there, so such a
   * body, however small it deflates, would be sent and dropped by all.
   * @param message_bytes Message::toByteArray().
   * @return The packed bytes; a null array before start() or for bytes past the bound.
   */
  [[nodiscard]] QByteArray pack( const QByteArray& message_bytes );

  /**
   * @brief pack()'s result as the link writes it, under the next send number: called in write order, once per frame written.
   * @param packed What pack() gave.
   * @return The frame's payload (the packed bytes themselves on an unencrypted link); a null array before start(), at the counter's limit or when the cipher failed -- nothing is sent then, and the link closes.
   */
  [[nodiscard]] QByteArray encrypt( const QByteArray& packed );

  /** @brief pack() then encrypt(), for a socket that writes each frame at once. */
  [[nodiscard]] QByteArray seal( const QByteArray& message_bytes );

  /**
   * @brief A frame's payload as Message::fromByteArray() reads it, under the next receive number.
   * @param payload What the link read, its length prefix gone.
   * @param failure Set to why nothing came back; must not be null.
   * @return The Message's bytes; empty when *failure is not None.
   */
  [[nodiscard]] QByteArray open( const QByteArray& payload, Failure* failure );

private:
  void wipeKeys() noexcept;

  SmartFrameCompression m_smartCompression;
  QByteArray m_sendKey;
  QByteArray m_receiveKey;
  quint64 m_sendCounter = 0;
  quint64 m_receiveCounter = 0;
  bool m_isStarted = false;
  bool m_isCompressed = false;
  bool m_isEncrypted = false;
};

#endif // MM_LINKFRAMESEAL_H
