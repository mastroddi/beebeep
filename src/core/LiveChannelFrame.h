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


#ifndef MM_LIVECHANNELFRAME_H
#define MM_LIVECHANNELFRAME_H

#include "AesGcm.h"
#include "LiveChannelSecretKeys.h"

#include <QByteArray>

#include <array>
#include <optional>

/**
 * @class LiveChannelFrame
 * @brief The sealed datagram of a session's LiveChannel: a compact header, its stream and sequence masked, AES-256-GCM over the timestamp and the payload with the unmasked header as associated data.
 *
 *     marker (1) | receiverId (4) | streamId (1, masked) | sequence (2, or 4 with L; masked)
 *     AES-256-GCM( timestamp (2, or 4 with L) | payload ) | tag (16)
 *
 * The marker, bit 7 first: `11` (a value of 192-255, outside every range
 * RFC 7983 gives to STUN, DTLS, TURN and RTP) | layout (2 bits, 0) | L | H
 * (header protection, set on every frame) | a reserved bit | the mode (0
 * Sequenced; 1 Reliable, reserved). Everything but layout 0 with H set and
 * the reserved bit and the mode clear is refused before any crypto, so
 * those bits stay free for a later format.
 *
 * **Header protection** (RFC 9147 4.2.3, RFC 9001 5.4): the stream id and
 * the sequence are XORed with the first 5 bytes of AES-256-ECB( mask key,
 * sample ), the sample being the 16 bytes right after the clear header --
 * 8 bytes, or 10 with L -- which always exist (a timestamp and the tag
 * follow). An observer no longer reads the packet rate, the loss or which
 * stream a datagram is. **L stays clear, deliberately**: an L frame is 4
 * bytes longer, which under a constant bitrate shows it anyway, and
 * masking it would only buy a fixed sample offset. Flipped in flight, it
 * moves the sample: the unmask gives garbage and the tag fails.
 * **The receiver id stays clear**: it is the lookup; it is one per path
 * instead (LiveChannelSecretKeys).
 *
 * The same bytes travel as a UDP datagram or, on the fallback, inside a
 * Message::Type::LiveChannelFrame on the direct TCP link: **a frame is
 * sealed once**, the path only carries it. Sockets, keys and counters are
 * not here (LiveChannelSendKey, LiveChannelReceiveKey): this is the codec,
 * free functions over raw keys so that a test can pin every byte.
 *
 * **The wire carries the counter's low 16 bits; the nonce always takes the
 * full counter** (RFC 3711 3.3.1, RFC 9147 4.2.2): direction, stream and the
 * 32-bit counter, never sent. The receiver rebuilds the counter from its
 * highest authenticated one (rebuildSequence()); an L frame carries all 32
 * bits, so a receiver that lost count recovers. A nonce built from the wire
 * bits would repeat every 65,536 frames -- the one thing GCM never forgives.
 * wireSequence() is the one place wire bits are made. **Deliberately the
 * stream id in the nonce**: the counter is per stream.
 *
 * **The receiver id names the receiver's pair, chosen by the receiver**
 * (WireGuard's receiver index): random, unique within its channel, told in
 * the key material. It finds key and peer before any crypto without the
 * key's fingerprint on the wire, so a flow is not linked to its key.
 * **The timestamp is inside the ciphertext**: hidden, still authenticated.
 */
class LiveChannelFrame
{
public:
  /** The oldest header format this build reads. */
  static constexpr quint8 c_oldestFormat = 3;
  /** The newest header format this build speaks: carried in the key material, each sender seals at the lower of the two sides'. */
  static constexpr quint8 c_newestFormat = 3;

  /** The marker's fixed top bits, and the mask that reads them. */
  static constexpr quint8 c_markerTag = 0xC0;
  static constexpr quint8 c_markerTagMask = 0xC0;
  /** The marker's layout, bits 5-4: 0 the only one. */
  static constexpr quint8 c_markerLayoutMask = 0x30;
  /** L: the sequence and the inner timestamp are 32 bits. */
  static constexpr quint8 c_markerLong = 0x08;
  /** H: header protection, the stream and the sequence masked; required. */
  static constexpr quint8 c_markerProtected = 0x04;
  /** Reserved: refused when set. */
  static constexpr quint8 c_markerReserved = 0x02;
  /** The mode: 1 is Reliable, reserved, refused. */
  static constexpr quint8 c_markerReliable = 0x01;

  static constexpr int c_receiverIdSize = 4;
  static constexpr int c_shortHeaderSize = 1 + c_receiverIdSize + 1 + 2;
  static constexpr int c_longHeaderSize = 1 + c_receiverIdSize + 1 + 4;
  static constexpr int c_shortTimestampSize = 2;
  static constexpr int c_longTimestampSize = 4;
  /** A local fingerprint of a key: compared and logged, never sent. */
  static constexpr int c_fingerprintSize = 8;
  /** IPv6's minimum MTU less the IPv6 and UDP headers, NetworkDiscoveryProtocol's own bound: a frame is never fragmented on any path. */
  static constexpr int c_maxDatagramBytes = 1232;
  /** The most a plugin may hand over: what fits an L frame, the larger header, so every frame fits whichever it becomes. */
  static constexpr int c_maxPayloadBytes = c_maxDatagramBytes - c_longHeaderSize - c_longTimestampSize - AesGcm::c_tagSize;
  /** The channel's own stream (probe, keepalive): never handed to the plugin, whose streams are 0-254. */
  static constexpr quint8 c_channelStreamId = 255;

  /** @brief Which way a key seals: the first byte of the nonce. */
  enum class Direction : quint8
  {
    FromInviter = 0, /**< The session's inviter to a participant. */
    ToInviter = 1,   /**< A participant to the inviter. */
    NumDirections
  };

  /** @brief Why a datagram was not even opened -- counted liveChannelUnframed, never logged above debug. */
  enum class Rejection : quint8
  {
    None = 0,
    TooShort,
    BadMarker,
    UnknownFormat,
    BadFlags,
    NumRejections
  };

  /** @brief The header as read: its clear part by readHeader(), the masked part once unmask() ran; unmasked, the associated data of the seal. */
  struct Header
  {
    bool longSequence{ false };  /**< L: the wire sequence and the inner timestamp are 32 bits. */
    quint32 receiverId{ 0 };
    quint8 streamId{ 0 };        /**< Valid once unmasked. */
    quint32 wireSequence{ 0 };   /**< The counter's low 16 bits, or all 32 with L: never a nonce by itself. Valid once unmasked. */
    int size{ c_shortHeaderSize };
    bool unmasked{ false };
  };

  /** @brief What open() gave back: the payload and the timestamp as the wire held it (16 bits, or 32 with L). */
  struct Opened
  {
    quint32 wireTimestamp{ 0 };
    QByteArray payload;
  };

  /** @brief A direction secret's local fingerprint: the first c_fingerprintSize bytes of SHA-256( "beebeep-live-fp-v1" | secret ). Never on the wire. */
  [[nodiscard]] static QByteArray fingerprintOf( const quint8* secret );

  /** @brief The 12-byte GCM nonce: direction | stream | 6 zero bytes | the full counter (big-endian). Unique per key by construction. */
  [[nodiscard]] static std::array<quint8, AesGcm::c_nonceSize> nonceFor( Direction direction, quint8 stream_id, quint32 counter ) noexcept;

  /** @brief The sequence the wire carries for counter: its low 16 bits, or all 32 for an L frame. The one place wire bits are made. */
  [[nodiscard]] static constexpr quint32 wireSequence( quint32 counter, bool long_sequence ) noexcept { return long_sequence ? counter : ( counter & 0xFFFFu ); }

  /** @brief The counter whose low 16 bits are wire and which is nearest to highest + 1 (RFC 3711 3.3.1): the one candidate a receiver tries. */
  [[nodiscard]] static constexpr quint32 rebuildSequence( quint32 highest, quint16 wire ) noexcept
  {
    const quint32 expected = highest + 1;
    const quint16 ahead = static_cast<quint16>( wire - static_cast<quint16>( expected ) );
    // 0-32768 ahead goes forward (a tie goes up), 32769-65535 is behind.
    return ahead <= 0x8000u ? expected + ahead : expected - static_cast<quint32>( 0x10000u - ahead );
  }

  /** @brief The 32-bit timestamp whose low 16 bits are wire and which is nearest to expected: modulo 2^32, as the sender's clock is. */
  [[nodiscard]] static constexpr quint32 rebuildTimestamp( quint32 expected, quint16 wire ) noexcept { return rebuildSequence( expected - 1, wire ); }

  /**
   * @brief Seals timestamp and payload under keys: the header, then the ciphertext and the tag, then the header's stream and sequence masked.
   * @param keys What the direction secret of that direction derives.
   * @param direction Which way the key seals: it enters the nonce.
   * @param receiver_id The receiver's id for this pair, as its material told it.
   * @param stream_id The stream; its counter is per stream.
   * @param counter The stream's full counter, from 1, unused under this key.
   * @param long_sequence L: the sequence and the timestamp go in full.
   * @param timestamp_msecs The sender's monotonic media clock, modulo 2^32; its low 16 bits only on a short frame.
   * @param payload At most c_maxPayloadBytes.
   * @return The datagram; empty when the payload is over c_maxPayloadBytes, the counter 0 or the cipher failed.
   */
  [[nodiscard]] static QByteArray seal( const LiveChannelSecretKeys& keys, Direction direction, quint32 receiver_id, quint8 stream_id, quint32 counter, bool long_sequence,
                                        quint32 timestamp_msecs, const QByteArray& payload );

  /**
   * @brief Reads and checks the clear header, before any crypto: the length, the marker, the receiver id. The stream and the sequence wait for unmask().
   * @param datagram A received datagram, untrusted.
   * @param rejection Optional: why it failed, Rejection::None on success.
   */
  [[nodiscard]] static std::optional<Header> readHeader( const QByteArray& datagram, Rejection* rejection = nullptr );

  /**
   * @brief Removes the mask from the stream id and the sequence of a header readHeader() accepted, under the pair the receiver id named.
   * @param keys What the sender's direction secret derives.
   * @param datagram The same bytes readHeader() read.
   * @param header What readHeader() returned for datagram; its stream id and sequence are set from the unmasked bytes.
   * @return False when the mask cannot be drawn, or an L frame unmasks to a sequence of 0 (never sealed: a forgery or a flipped bit).
   */
  [[nodiscard]] static bool unmask( const LiveChannelSecretKeys& keys, const QByteArray& datagram, Header& header );

  /**
   * @brief Opens a datagram readHeader() accepted and unmask() unmasked: GCM with the unmasked header as associated data, the nonce from counter.
   * @param keys What the sender's direction secret derives.
   * @param direction The direction the sender sealed in.
   * @param header What readHeader() returned for datagram.
   * @param counter The full counter: the wire's with L, else rebuildSequence()'s one candidate.
   * @param datagram The same bytes readHeader() read.
   * @param ok False on a failed authentication (another key, a wrong counter, any byte tampered).
   */
  [[nodiscard]] static Opened open( const LiveChannelSecretKeys& keys, Direction direction, const Header& header, quint32 counter, const QByteArray& datagram, bool* ok );
};

#endif // MM_LIVECHANNELFRAME_H
