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


#ifndef MM_LIVECHANNELSENDKEY_H
#define MM_LIVECHANNELSENDKEY_H

#include "LiveChannelFrame.h"

#include <QByteArray>

#include <array>
#include <functional>
#include <memory>

class PluginSessionControlPayload;

/**
 * @class LiveChannelSendKey
 * @brief One direction's sending key of a LiveChannel pair, **with its per-stream counters and its fingerprint, as one object**.
 *
 * **Key and counters live and die together**: a GCM nonce repeats the
 * moment a sequence counter restarts under a key that survives, so
 * nothing here can reset a counter -- there is no setter, no copy, no
 * move. The only way to seal consumes the next sequence of its stream;
 * the only way to start again from 1 is mint(), which draws a new key. A
 * re-posted Start or Ack( 0 ) carries the same key only because the same
 * object is still alive; a participant replaced, a runtime restarted, a
 * channel closed and reopened each mint anew. The key bytes are wiped
 * (OPENSSL_cleanse) when the object goes, and never leave it except into
 * the one control payload that carries them (writeMaterialInto()) --
 * never logged, never on the console.
 *
 * **The bytes are a direction secret, never a key**: the seal key, the
 * header mask's key and this side's receiver ids are derived from it
 * (LiveChannelSecretKeys). **Its ids are where this side is reached**:
 * the peer, holding the secret, addresses this side's frames under them,
 * and the channel that minted it makes them unique among its pairs.
 */
class LiveChannelSendKey
{
public:
  /** @brief Fills size bytes of fresh key material: QRandomGenerator::system() in production, fixed bytes in a test. */
  using KeySource = std::function<void( quint8* out, int size )>;

  /**
   * @brief The most frames one key seals, summed over its streams: 2^28.
   *
   * **Deliberately QUIC's confidentiality limit for AES-GCM**
   * (RFC 9001 section 6.6 and appendix B.1.1: 2^23 packets in general, 2^28
   * when no packet exceeds 2^11 bytes, as no LiveChannel frame does). Past it
   * the key is over and seal() refuses; a new pair mints a new key. At 50
   * frames a second, 62 days.
   */
  static constexpr quint64 c_maxSealedFrames = quint64( 1 ) << 28;

  /**
   * @brief A new key for direction, drawn from key_source, every stream at sequence 1.
   * @param direction Which way the key seals: it enters the nonce.
   * @param key_source Fills the direction secret; called again, up to c_maxMintDraws times, while the ids it gives are unusable. systemKeySource() in production.
   * @param max_sealed_frames The key's limit; never above c_maxSealedFrames (a test lowers it to reach the end).
   * @param first_counter Every stream's first counter, at least 1: a test starts it near 2^16 to cross the wire's wrap. A fresh key either way.
   * @return Null when the derivation failed, or c_maxMintDraws draws in a row gave an id of 0 or two equal ids (a broken key source).
   */
  [[nodiscard]] static std::unique_ptr<LiveChannelSendKey> mint( LiveChannelFrame::Direction direction, const KeySource& key_source,
                                                                quint64 max_sealed_frames = c_maxSealedFrames, quint32 first_counter = 1 );

  /** @brief The draws mint() makes before it gives up: a working random source needs one, the ids' clash being about 2^-25. */
  static constexpr int c_maxMintDraws = 8;

  /** @brief The production key source: QRandomGenerator::system(). */
  [[nodiscard]] static KeySource systemKeySource();

  ~LiveChannelSendKey();
  LiveChannelSendKey( const LiveChannelSendKey& ) = delete;
  LiveChannelSendKey& operator=( const LiveChannelSendKey& ) = delete;
  LiveChannelSendKey( LiveChannelSendKey&& ) = delete;
  LiveChannelSendKey& operator=( LiveChannelSendKey&& ) = delete;

  /** @brief The key's local fingerprint (LiveChannelFrame::fingerprintOf()): compared and logged, never sent. */
  [[nodiscard]] inline const QByteArray& fingerprint() const noexcept { return m_fingerprint; }
  [[nodiscard]] inline LiveChannelFrame::Direction direction() const noexcept { return m_direction; }

  /** @brief This side's receiver id index (0 the direct TCP link's, 1 to 15 one per UDP destination of the peer's frames): what the peer's frames to us carry. */
  [[nodiscard]] inline quint32 ownReceiverId( int index ) const noexcept { return mp_keys->receiverId( index ); }

  /** @brief Puts the key into control's direction-key field -- the one copy that leaves this object, straight into the payload that carries it. */
  void writeMaterialInto( PluginSessionControlPayload& control ) const;

  /** @brief A stream's frame goes long (L) when this many ms passed since its last one: a push-to-talk pause, a stalled device. */
  static constexpr quint32 c_defaultLongGapMsecs = 2000;

  /**
   * @brief Seals payload on stream_id with that stream's next counter, which is consumed.
   *
   * **The L rule**: the frame carries its full counter and timestamp when
   * force_long (the first frame after a path change, the caller's), when the
   * counter is below 4 (a stream's first frames, one may be lost), when its
   * low 8 bits are 0 (every 256th), or when long_gap_msecs passed since the
   * stream's last frame. A receiver that lost count recovers at the next one.
   *
   * @param receiver_id The peer's receiver id for this pair, from its material.
   * @param stream_id The plugin's own stream number; each has its own counter.
   * @param timestamp_msecs The sender's monotonic media clock, modulo 2^32.
   * @param payload At most LiveChannelFrame::c_maxPayloadBytes.
   * @param force_long Seal an L frame whatever the counter.
   * @param long_gap_msecs [Plugins] liveChannelLongGapMsecs.
   * @return The datagram; empty -- and no counter consumed -- for a payload over LiveChannelFrame::c_maxPayloadBytes, once the key sealed its
   *         limit of frames, or once the stream's counter is exhausted (it never wraps).
   */
  [[nodiscard]] QByteArray seal( quint32 receiver_id, quint8 stream_id, quint32 timestamp_msecs, const QByteArray& payload, bool force_long = false,
                                 quint32 long_gap_msecs = c_defaultLongGapMsecs );

  /** @brief The last sequence sealed on stream_id; 0 before the first. */
  [[nodiscard]] quint32 lastSequence( quint8 stream_id ) const noexcept;

  /** @brief The frames this key sealed, every stream together. */
  [[nodiscard]] inline quint64 sealedFrames() const noexcept { return m_sealedFrames; }

  /** @brief Whether the key sealed its limit: nothing more is sealed under it. */
  [[nodiscard]] inline bool exhausted() const noexcept { return m_sealedFrames >= m_maxSealedFrames; }

private:
  LiveChannelSendKey( LiveChannelFrame::Direction direction, quint64 max_sealed_frames );

  std::array<quint8, LiveChannelSecretKeys::c_secretSize> m_key{}; /**< The direction secret: carried, fingerprinted, never a key itself. */
  std::unique_ptr<LiveChannelSecretKeys> mp_keys;
  std::array<quint32, 256> m_nextSequence{}; /**< Per stream; 0 = exhausted (the top was used), never back to 1 under this key. */
  std::array<quint32, 256> m_lastTimestamp{}; /**< Per stream, the last sealed frame's: the long-gap rule. */
  QByteArray m_fingerprint;
  LiveChannelFrame::Direction m_direction;
  quint64 m_maxSealedFrames;
  quint64 m_sealedFrames{ 0 };
};

#endif // MM_LIVECHANNELSENDKEY_H
