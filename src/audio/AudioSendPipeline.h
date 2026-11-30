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

#ifndef MM_AUDIOSENDPIPELINE_H
#define MM_AUDIOSENDPIPELINE_H

#include "AudioLevelMeter.h"
#include "OpusFrameEncoder.h"

#include <span>
#include <vector>

class AudioFrameChannelInterface;
class AudioProcessorInterface;

/**
 * @class AudioSendPipeline
 * @brief The talking half of a voice link: captured samples in, encoded frames out to a channel.
 *
 * Samples arrive in chunks of any length (pushCaptured(), the capture
 * backend's handler), are cut into 10 ms chunks for the processor, then
 * into Opus frames, each sent as an AudioMediaFrame with the flags of the
 * moment.
 *
 * **Mute and hold keep the encoder running on silence**: a silent Opus
 * frame is a few bytes, and the far end's playout keeps its clock instead
 * of starting again after every pause. The frame says why it is silent.
 *
 * Not a QObject and not thread-safe: it runs on whatever thread delivers
 * the samples (a call's media thread), as does the channel it is given.
 */
class AudioSendPipeline
{
public:
  /**
   * @param config The encoder's numbers, already clamped(); its frame duration must be the far end's jitter buffer's.
   * @param processor Not owned; outlives the pipeline. Its capture side runs here.
   * @param channel Not owned; outlives the pipeline.
   */
  AudioSendPipeline( const OpusEncoderConfig& config, AudioProcessorInterface* processor, AudioFrameChannelInterface* channel );

  AudioSendPipeline( const AudioSendPipeline& ) = delete;
  AudioSendPipeline& operator=( const AudioSendPipeline& ) = delete;
  AudioSendPipeline( AudioSendPipeline&& ) = delete;
  AudioSendPipeline& operator=( AudioSendPipeline&& ) = delete;

  /** @brief False if the encoder could not be created. */
  [[nodiscard]] bool isValid() const noexcept { return m_encoder.isValid(); }

  /** @brief The encoder, for its configuration and look-ahead. */
  [[nodiscard]] const OpusFrameEncoder& encoder() const noexcept { return m_encoder; }

  /** @brief Takes captured samples (48 kHz, mono, float), sending every frame they complete. */
  void pushCaptured( std::span<const float> samples );

  [[nodiscard]] bool isMuted() const noexcept { return m_muted; }
  void setMuted( bool muted ) noexcept { m_muted = muted; }

  [[nodiscard]] bool isOnHold() const noexcept { return m_onHold; }
  void setOnHold( bool on_hold ) noexcept { m_onHold = on_hold; }

  /** @brief The encoder's bitrate and protected loss from the next frame on (OpusFrameEncoder::setBitrateBps(), setExpectedLossPercent()). */
  void setEncoderTargets( int bitrate_bps, int loss_percent );

  /**
   * @brief The frame duration from the next frame boundary on: what is gathered for the current frame is sent at the old duration first.
   * @param frame_msecs 20, 40 or 60 (rounded as OpusEncoderConfig::clamped() does); the far end must read each frame's duration.
   */
  void setFrameMsecs( int frame_msecs );

  /** @brief The frame duration in use now, or the one waiting for the next boundary. */
  [[nodiscard]] int frameMsecs() const noexcept { return m_pendingFrameMsecs > 0 ? m_pendingFrameMsecs : m_encoder.config().frameMsecs; }

  /** @brief The microphone's level after the processor, measured on every chunk -- muted or not, so a meter shows the user is heard by nobody. */
  [[nodiscard]] const AudioLevelMeter& captureLevel() const noexcept { return m_captureLevel; }

  /** @brief Frames sent so far. */
  [[nodiscard]] qint64 framesSent() const noexcept { return m_framesSent; }

  /** @brief Bytes of Opus packets sent so far, without the frame's own header. */
  [[nodiscard]] qint64 packetBytesSent() const noexcept { return m_packetBytesSent; }

private:
  void processChunk();
  void sendFrame();

  OpusFrameEncoder m_encoder;
  AudioProcessorInterface* mp_processor;
  AudioFrameChannelInterface* mp_channel;
  std::vector<float> m_chunk;
  std::vector<float> m_frame;
  int m_pendingFrameMsecs = 0; ///< A new duration waiting for the frame being gathered to be sent; 0: none
  bool m_muted = false;
  bool m_onHold = false;
  AudioLevelMeter m_captureLevel;
  qint64 m_framesSent = 0;
  qint64 m_packetBytesSent = 0;
};

#endif // MM_AUDIOSENDPIPELINE_H
