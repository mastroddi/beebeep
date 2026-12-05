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

#ifndef MM_WAVREADER_H
#define MM_WAVREADER_H

#include <QByteArray>

#include <vector>

/**
 * @class WavReader
 * @brief Reads a RIFF/WAVE stream's samples, mixed down to one channel: what a BeeBEEP 5.x records a voice note as.
 *
 * PCM at 8, 16, 24 or 32 bits, IEEE float at 32, plain or
 * `WAVE_FORMAT_EXTENSIBLE`, one to eight channels at any rate from 8 kHz
 * to 192 kHz. Chunks it does not know (`LIST`, `fact`) are skipped.
 *
 * **Deliberately lenient on one size only**: a data chunk whose size says 0
 * or 0xFFFFFFFF is a recorder that never went back to fill it in, and its
 * data runs to the end of the bytes; any other size past the end is a cut
 * stream, and gives nothing.
 */
class WavReader
{
public:
  /** @brief The lowest and the highest rate a stream may have. */
  static constexpr int c_minSampleRate = 8000;
  static constexpr int c_maxSampleRate = 192000;

  /** @brief The most channels a stream may have. */
  static constexpr int c_maxChannels = 8;

  /**
   * @brief Reads the stream's header only: its format and where its samples are. No sample is decoded, nothing is allocated.
   * @param bytes The whole stream, shared, never copied.
   */
  explicit WavReader( const QByteArray& bytes );

  /** @brief True when the bytes are a WAVE stream this reader takes, whole. */
  [[nodiscard]] bool isValid() const noexcept { return m_valid; }
  /** @brief The stream's rate in Hz; 0 when not valid. */
  [[nodiscard]] int sampleRate() const noexcept { return m_rate; }
  /** @brief The frames the bytes hold (one sample of each channel), counted from the bytes there, never from a size field alone; 0 when not valid. */
  [[nodiscard]] qint64 frameCount() const noexcept { return m_frames; }
  /** @brief How long the stream plays, from frameCount(); 0 when not valid. */
  [[nodiscard]] qint64 durationMs() const noexcept { return m_rate > 0 ? m_frames * 1000 / m_rate : 0; }

  /**
   * @brief Decodes count frames from first_frame into mono samples in [-1, 1], each frame the mean of its channels.
   * @param first_frame The first frame to decode, from 0.
   * @param count How many frames to decode.
   * @param out Replaced by the samples; fewer than count past the end, none when not valid.
   */
  void readMono( qint64 first_frame, qint64 count, std::vector<float>& out ) const;

  /**
   * @brief Decodes bytes whole into mono samples in [-1, 1], each frame the mean of its channels.
   * @param bytes The whole stream.
   * @param sample_rate Set to the stream's rate in Hz.
   * @param ok Set to false if the bytes are not a WAVE stream this reader takes, or are cut short.
   * @return The samples; empty on failure, and for a stream with no samples.
   */
  [[nodiscard]] static std::vector<float> readMono( const QByteArray& bytes, int* sample_rate, bool* ok = nullptr );

private:
  QByteArray m_bytes;
  bool m_valid = false;
  quint16 m_format = 0;
  int m_channels = 0;
  int m_rate = 0;
  int m_bits = 0;
  int m_blockAlign = 0;
  qsizetype m_dataOffset = 0;
  qint64 m_frames = 0;
};

#endif // MM_WAVREADER_H
