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

#ifndef MM_OPUSFRAMEDECODER_H
#define MM_OPUSFRAMEDECODER_H

#include <QByteArray>
#include <QString>

#include <vector>

struct OpusDecoder;

/**
 * @class OpusFrameDecoder
 * @brief Decodes Opus packets into the pipeline's samples (48 kHz, mono, float), and stands in for a packet that never came.
 *
 * Three ways to produce a frame, the three a jitter buffer asks for: a
 * packet that arrived (decode()), a lost one rebuilt from the forward error
 * correction carried by the next (decodeFec()), and a lost one with nothing
 * to rebuild it from (conceal()). Each appends to the caller's vector.
 *
 * **The decoder's complexity is a number of its own**: 5 and above turn on
 * libopus's deep packet-loss concealment, 7 and above its speech
 * enhancement -- both cost CPU, both off (0) until measured.
 */
class OpusFrameDecoder
{
public:
  /** @brief The longest frame Opus has: 120 ms at 48 kHz. */
  static constexpr int c_maxFrameSamples = 5760;

  explicit OpusFrameDecoder( int complexity = 0 );
  ~OpusFrameDecoder();

  OpusFrameDecoder( const OpusFrameDecoder& ) = delete;
  OpusFrameDecoder& operator=( const OpusFrameDecoder& ) = delete;
  OpusFrameDecoder( OpusFrameDecoder&& ) = delete;
  OpusFrameDecoder& operator=( OpusFrameDecoder&& ) = delete;

  /** @brief False if libopus could not create the decoder; errorString() says why. */
  [[nodiscard]] bool isValid() const noexcept { return mp_decoder != nullptr; }
  [[nodiscard]] const QString& errorString() const noexcept { return m_errorString; }

  /**
   * @brief Decodes one packet, appending its samples to output.
   * @return The samples appended; negative if the packet is corrupt (nothing appended).
   */
  int decode( const QByteArray& packet, std::vector<float>& output );

  /**
   * @brief Rebuilds the frame before next_packet from the redundancy next_packet carries, appending frame_samples samples.
   *
   * Without redundancy in the packet libopus conceals instead: frame_samples are appended either way.
   * @return The samples appended; negative on failure.
   */
  int decodeFec( const QByteArray& next_packet, int frame_samples, std::vector<float>& output );

  /** @brief Appends frame_samples samples that continue the voice plausibly over a lost frame. */
  int conceal( int frame_samples, std::vector<float>& output );

  /** @brief Packets that failed to decode so far. */
  [[nodiscard]] qint64 failures() const noexcept { return m_failures; }

  /** @brief Forgets the decoder's state, as at a new stream. */
  void reset();

private:
  int decodeInto( const unsigned char* data, int bytes, int frame_samples, bool fec, std::vector<float>& output );

  /** @brief A failure is logged once in this many: corrupt packets come from the far end, at fifty a second. */
  static constexpr qint64 c_failureLogInterval = 500;

  OpusDecoder* mp_decoder = nullptr;
  QString m_errorString;
  qint64 m_failures = 0;
};

#endif // MM_OPUSFRAMEDECODER_H
