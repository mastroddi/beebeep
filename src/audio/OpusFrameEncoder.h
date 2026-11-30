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

#ifndef MM_OPUSFRAMEENCODER_H
#define MM_OPUSFRAMEENCODER_H

#include "OpusEncoderConfig.h"

#include <QByteArray>
#include <QString>

#include <span>

struct OpusEncoder;

/**
 * @class OpusFrameEncoder
 * @brief Encodes the pipeline's samples (48 kHz, mono, float) into Opus packets, one frame at a time.
 *
 * A thin owner of libopus's encoder in its VoIP application: the numbers
 * come from an OpusEncoderConfig, already clamped by the constructor.
 * Not copyable; used from one thread at a time.
 */
class OpusFrameEncoder
{
public:
  /** @brief The largest packet this encoder writes: far above what 64 kbit/s needs in 60 ms (480 bytes). */
  static constexpr int c_maxPacketBytes = 1275;

  explicit OpusFrameEncoder( const OpusEncoderConfig& config );
  ~OpusFrameEncoder();

  OpusFrameEncoder( const OpusFrameEncoder& ) = delete;
  OpusFrameEncoder& operator=( const OpusFrameEncoder& ) = delete;
  OpusFrameEncoder( OpusFrameEncoder&& ) = delete;
  OpusFrameEncoder& operator=( OpusFrameEncoder&& ) = delete;

  /** @brief False if libopus refused the configuration; errorString() says why. */
  [[nodiscard]] bool isValid() const noexcept { return mp_encoder != nullptr; }
  [[nodiscard]] const QString& errorString() const noexcept { return m_errorString; }

  /** @brief The configuration in use, after clamping. */
  [[nodiscard]] const OpusEncoderConfig& config() const noexcept { return m_config; }

  /** @brief Samples one encode() takes: the frame duration at 48 kHz. */
  [[nodiscard]] int frameSamples() const noexcept;

  /** @brief The encoder's look-ahead in samples at 48 kHz: what an Ogg/Opus file's pre-skip says. */
  [[nodiscard]] int lookaheadSamples() const noexcept { return m_lookaheadSamples; }

  /**
   * @brief Encodes exactly frameSamples() samples.
   * @return The packet; empty if the frame has the wrong length or libopus fails.
   */
  [[nodiscard]] QByteArray encode( std::span<const float> frame );

  /** @brief Changes the target bit rate while encoding, clamped to the config's bounds. */
  void setBitrateBps( int bitrate_bps );

  /** @brief Changes the loss the in-band FEC protects against while encoding, 0 to OpusEncoderConfig::c_maxExpectedLossPercent. */
  void setExpectedLossPercent( int loss_percent );

  /**
   * @brief Changes the frame duration from the next encode() on, rounded to an allowed one (OpusEncoderConfig::clamped()).
   *
   * **Deliberately the same encoder**: libopus takes the frame size at every
   * call and keeps its state across a change, so nothing clicks; a new
   * encoder would start from silence.
   */
  void setFrameMsecs( int frame_msecs );

  /** @brief The version string of the libopus linked, as libopus states it. */
  [[nodiscard]] static QString libraryVersion();

private:
  OpusEncoderConfig m_config;
  OpusEncoder* mp_encoder = nullptr;
  int m_lookaheadSamples = 0;
  QString m_errorString;
};

#endif // MM_OPUSFRAMEENCODER_H
