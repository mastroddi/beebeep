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

#ifndef MM_CALLVOICEPAYLOAD_H
#define MM_CALLVOICEPAYLOAD_H

#include <QByteArray>
#include <QList>

/**
 * @brief A few voice frames of a push-to-talk burst, sent as the plugin's data where no live channel reaches (one Bluetooth hop).
 *
 * `QDataStream` `Qt_6_0`, big-endian:
 *
 *     magic (quint8 0xF7) | version (quint8, 1) | burstId (quint16) | sequence (quint16, the first frame's in the burst)
 *     | timestampMsecs (quint32, the sender's monotonic clock at the first frame) | frameMsecs (quint8) | flags (quint8, bit 0: last)
 *     | mediaPrefix (quint8, AudioMediaFrame's prefix: format, codec, hold, mute) | count (quint8) | count x ( length (quint16) | packet )
 *
 * **One prefix for the whole payload**, not one per frame: a payload is
 * one burst's slice, with one codec and one mute and hold state, and on
 * Bluetooth every byte counts. The receiver gives each frame its prefix back
 * (AudioMediaFrame::fromPrefix()), so a codec it does not decode is
 * concealed exactly as on the live channel.
 *
 * **The magic tells it from a CallControlPayload**, whose first byte is its
 * format version: both are this plugin's data on the same session.
 * **Sent Fresh**, never retransmitted: a voice frame late is a frame lost.
 * **Two frames of 60 ms per message** on Bluetooth: there the number of
 * messages costs more than their bytes. **Fields only grow**: a reader
 * ignores what follows the frames.
 */
class CallVoicePayload
{
public:
  static constexpr quint8 c_magic = 0xF7;
  static constexpr quint8 c_version = 1;
  /** @brief The oldest version this build reads. */
  static constexpr quint8 c_oldestReadableVersion = 1;
  /** @brief At most this many frames a sender puts in one message. */
  static constexpr int c_maxFramesSent = 8;
  /** @brief At most this many frames a reader takes: room for a later sender's 120 ms and longer packets, refused past it. */
  static constexpr int c_maxFrames = 32;
  /** @brief Opus's own ceiling for one frame. */
  static constexpr int c_maxFrameBytes = 1275;

  quint16 burstId = 0;
  quint16 sequence = 0;
  quint32 timestampMsecs = 0;
  quint8 frameMsecs = 60;
  bool last = false;
  quint8 mediaPrefix = 0;      ///< AudioMediaFrame's prefix byte, for every frame of the payload
  QList<QByteArray> frames;    ///< The codec's packets, without their prefix; an empty one is a gap at its place

  /**
   * @brief Frame index's sequence number: its position in the payload counts, an empty frame's too.
   *
   * **Deliberately positional**: an empty frame is kept where it stands, so the
   * frames after it keep their sequence and time and the receiver's jitter
   * buffer sees one missing sequence, which it conceals.
   */
  [[nodiscard]] quint32 sequenceOf( qsizetype index ) const noexcept { return static_cast<quint32>( sequence ) + static_cast<quint32>( index ); }
  /** @brief Frame index's time at the sender, in its milliseconds: timestampMsecs plus index frames. */
  [[nodiscard]] quint32 senderMsecsOf( qsizetype index ) const noexcept { return timestampMsecs + static_cast<quint32>( index ) * frameMsecs; }

  /** @brief True when \p bytes starts with the magic: a voice payload, not a control. */
  [[nodiscard]] static bool looksLikeVoice( const QByteArray& bytes ) noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads a payload of the far end.
   * @param bytes Untrusted; a newer version's trailing fields are ignored.
   * @param ok Set to false for another magic, a truncated payload, no frame duration, or a count or a frame past the ceilings.
   */
  [[nodiscard]] static CallVoicePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );
};

#endif // MM_CALLVOICEPAYLOAD_H
