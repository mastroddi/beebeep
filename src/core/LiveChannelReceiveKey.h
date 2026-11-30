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


#ifndef MM_LIVECHANNELRECEIVEKEY_H
#define MM_LIVECHANNELRECEIVEKEY_H

#include "LiveChannelFrame.h"
#include "LiveChannelReplayWindow.h"

#include <QByteArray>

#include <array>
#include <memory>

/**
 * @class LiveChannelReceiveKey
 * @brief A peer's sending key as this side holds it, with the replay window of each of its streams.
 *
 * Built from the material the peer's Start or Ack( 0 ) carried: the
 * peer's direction secret, from which its seal key, its mask key and its
 * receiver ids are derived (LiveChannelSecretKeys); everything wiped when
 * the object goes. unmask() then open() are the whole receiving rule of a
 * datagram that readHeader() accepted: **the mask off, GCM, the window
 * after** -- a forged datagram fails the open and never moves a window.
 *
 * **The counter is rebuilt from authenticated state only**
 * (RFC 3711 3.3.1): a short frame's 16 wire bits give the one counter nearest the
 * stream's highest accepted + 1, and only that one is tried -- a second
 * guess on a failure would multiply the decryptions an attacker can force.
 * A stream's first frames come long (L): a short frame before any accepted
 * one is dropped as Late, before any crypto and uncounted. One state per
 * stream, whatever path carried the frame. **The timestamp the same way**,
 * against this side's clock: the last accepted frame's sender time plus
 * the time passed here, its low 16 bits from the frame.
 */
class LiveChannelReceiveKey
{
public:
  /** @brief What open() made of a datagram. */
  enum class Outcome : quint8
  {
    Delivered,  /**< Opened, newer than anything before on its stream. */
    OutOfOrder, /**< Opened, below the highest but inside the window and new: delivered as well. */
    Duplicate,  /**< Opened, already seen: a replay, or the same frame by the other path. Dropped. */
    Late,       /**< Opened, older than the window. Dropped. */
    AuthFailed  /**< Did not open: another key, a byte tampered. Dropped. */
  };

  /** @brief The opened payload with its outcome, its full counter and the sender's time; payload empty unless Delivered or OutOfOrder. */
  struct Opened
  {
    Outcome outcome{ Outcome::AuthFailed };
    quint32 sequence{ 0 };       /**< The full counter, rebuilt. */
    quint32 timestampMsecs{ 0 }; /**< The sender's media clock, modulo 2^32, rebuilt. */
    QByteArray payload;
  };

  /**
   * @brief The most datagrams that fail to open under one key before it is retired: 2^36.
   *
   * **Deliberately DTLS 1.3's limit for AES-GCM** (RFC 9147 section 4.5.3):
   * each forgery tried teaches an attacker a little about the key's hash
   * subkey. Unreachable in a real call; the duty is the standard's. Past it
   * open() decrypts nothing more, and the peer's next key (a new pair) is
   * the only way on.
   */
  static constexpr quint64 c_maxAuthFailures = quint64( 1 ) << 36;

  /**
   * @brief The receiving side of a peer's key.
   * @param key_bytes The peer's direction secret, exactly LiveChannelSecretKeys::c_secretSize bytes, else nullptr (also when the derivation fails).
   * @param direction The direction the peer seals in.
   * @param window_size [Plugins] liveChannelReplayWindow.
   * @param max_auth_failures The key's limit; never above c_maxAuthFailures (a test lowers it to reach the end).
   */
  [[nodiscard]] static std::unique_ptr<LiveChannelReceiveKey> fromMaterial( const QByteArray& key_bytes, LiveChannelFrame::Direction direction, int window_size,
                                                                           quint64 max_auth_failures = c_maxAuthFailures );

  ~LiveChannelReceiveKey();
  LiveChannelReceiveKey( const LiveChannelReceiveKey& ) = delete;
  LiveChannelReceiveKey& operator=( const LiveChannelReceiveKey& ) = delete;
  LiveChannelReceiveKey( LiveChannelReceiveKey&& ) = delete;
  LiveChannelReceiveKey& operator=( LiveChannelReceiveKey&& ) = delete;

  /** @brief The key's local fingerprint (LiveChannelFrame::fingerprintOf()): compared and logged, never sent. */
  [[nodiscard]] inline const QByteArray& fingerprint() const noexcept { return m_fingerprint; }

  /** @brief The peer's receiver id index, from its secret: what this side's frames to it carry (0 on the direct TCP link, 1 to 15 one per UDP destination). */
  [[nodiscard]] inline quint32 peerReceiverId( int index ) const noexcept { return mp_keys->receiverId( index ); }

  /**
   * @brief Removes the mask from a header readHeader() accepted (LiveChannelFrame::unmask()).
   * @return False for a frame that cannot be this key's -- an L frame unmasking to counter 0, a forgery or a bit flipped -- counted as a failure to
   *         open, as is any once the key is retired.
   */
  [[nodiscard]] bool unmask( LiveChannelFrame::Header& header, const QByteArray& datagram );

  /**
   * @brief Opens datagram (whose header readHeader() returned and unmask() unmasked) and runs its stream's window; AuthFailed without trying once the key is retired.
   * @param header What readHeader() returned for datagram, unmasked by unmask().
   * @param datagram The same bytes readHeader() read.
   * @param now_msecs This side's monotonic clock: what the timestamp of a short frame is rebuilt against.
   */
  [[nodiscard]] Opened open( const LiveChannelFrame::Header& header, const QByteArray& datagram, qint64 now_msecs );

  /** @brief Summed over every stream: the frames accepted, and the holes never filled (RTP's cumulative loss). */
  [[nodiscard]] quint64 accepted() const noexcept;
  [[nodiscard]] quint64 lost() const noexcept;

  /** @brief The datagrams that did not open under this key, counted until it is retired. */
  [[nodiscard]] inline quint64 authFailures() const noexcept { return m_authFailures; }

  /** @brief Whether too many datagrams failed to open: nothing more is decrypted under this key. */
  [[nodiscard]] inline bool retired() const noexcept { return m_authFailures >= m_maxAuthFailures; }

private:
  LiveChannelReceiveKey( LiveChannelFrame::Direction direction, int window_size, quint64 max_auth_failures );

  std::unique_ptr<LiveChannelSecretKeys> mp_keys;
  QByteArray m_fingerprint;
  std::array<quint32, 256> m_lastTimestamp{};      /**< Per stream, the newest accepted frame's sender time, rebuilt. */
  std::array<qint64, 256> m_lastTimestampAt{};     /**< Per stream, when it arrived on this side's clock. */
  LiveChannelFrame::Direction m_direction;
  int m_windowSize;
  quint64 m_maxAuthFailures;
  quint64 m_authFailures{ 0 };
  std::array<std::unique_ptr<LiveChannelReplayWindow>, 256> m_windows; /**< Per stream, made at its first opened datagram: bounded by 256 windows of m_windowSize bits. */
};

#endif // MM_LIVECHANNELRECEIVEKEY_H
