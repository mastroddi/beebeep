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

#ifndef MM_AUDIORECEIVEPIPELINE_H
#define MM_AUDIORECEIVEPIPELINE_H

#include "AudioClock.h"
#include "AudioLevelMeter.h"
#include "JitterBuffer.h"
#include "OpusFrameDecoder.h"

#include <span>
#include <vector>

class AudioProcessorInterface;

/**
 * @class AudioReceivePipeline
 * @brief The listening half of a voice link: the far end's frames in, samples out at the playout's pace.
 *
 * Frames go into a JitterBuffer as they arrive (receiveFrame(), the
 * channel's receiver). The playout pulls (fill()); each time the
 * decoded samples run short the buffer is asked for one frame period and
 * the decoder makes it -- the frame, the lost one rebuilt from the next
 * frame's redundancy, or a concealment -- and the processor's render side
 * sees each 10 ms of it when fill() hands it out, exactly as it will be
 * played: the echo canceller's reference.
 *
 * **Whoever calls fill() drives the playout**, never a timer here: the
 * buffer is pulled at that pace, so it must be a steady one -- a call's
 * AudioPlayout tick, never a sound device's own batches (a 170 ms quantum
 * would hand the buffer its frames and take them back in bursts).
 *
 * **Any frame duration, from 2.5 to 120 ms, and a change mid-call**: each
 * frame's duration is read from its packet (AudioCodecDuration), the
 * jitter buffer counts media time, and a conceal lasts as long as the
 * newest frame. The configuration's frameMsecs is only where it starts. A
 * frame that decodes to nothing is counted malformed and concealed.
 *
 * Not a QObject and not thread-safe: receiveFrame() and fill() run on one
 * thread (a call's media thread).
 */
class AudioReceivePipeline
{
public:
  /**
   * @param jitter The jitter buffer's numbers; its frame duration is the sender's.
   * @param decoder_complexity The Opus decoder's complexity (OpusFrameDecoder): 0 off, 5 and above deep loss concealment, 7 and above speech enhancement.
   * @param processor Not owned; outlives the pipeline. Its render side runs here.
   * @param clock Milliseconds, monotonic; the jitter buffer reads time from it. A test passes its own.
   */
  AudioReceivePipeline( const JitterBufferConfig& jitter, int decoder_complexity, AudioProcessorInterface* processor,
                        AudioClock clock = monotonicMsecs );

  AudioReceivePipeline( const AudioReceivePipeline& ) = delete;
  AudioReceivePipeline& operator=( const AudioReceivePipeline& ) = delete;
  AudioReceivePipeline( AudioReceivePipeline&& ) = delete;
  AudioReceivePipeline& operator=( AudioReceivePipeline&& ) = delete;

  /** @brief False if the decoder could not be created. */
  [[nodiscard]] bool isValid() const noexcept { return m_decoder.isValid(); }

  /** @brief Takes one frame of the far end as the channel delivered it. */
  void receiveFrame( quint32 sequence, qint64 sender_msecs, const QByteArray& frame );

  /** @brief Takes one frame of the far end that arrived at arrival_msecs on the monotonic clock (JitterBuffer::insert()'s arrival). */
  void receiveFrame( quint32 sequence, qint64 sender_msecs, const QByteArray& frame, qint64 arrival_msecs );

  /** @brief Fills every sample of out with what plays next (48 kHz, mono, float): a playout's source. */
  void fill( std::span<float> out );

  [[nodiscard]] const JitterBuffer& jitterBuffer() const noexcept { return m_jitterBuffer; }

  /** @brief The far end's frames now come another way: the jitter buffer's statistics start again (JitterBuffer::restartStatistics()). */
  void restartJitterStatistics() { m_jitterBuffer.restartStatistics(); }

  /** @brief The far end's flags as its last frame played said them. */
  [[nodiscard]] bool isFarEndMuted() const noexcept { return m_farEndMuted; }
  [[nodiscard]] bool isFarEndOnHold() const noexcept { return m_farEndOnHold; }

  /** @brief The level of what is played, measured on every 10 ms. */
  [[nodiscard]] const AudioLevelMeter& playbackLevel() const noexcept { return m_playbackLevel; }

  /** @brief Frames whose bytes or Opus packet could not be read, or that decode to another duration: played as a concealment. */
  [[nodiscard]] qint64 malformedFrames() const noexcept { return m_malformedFrames; }

  /** @brief Frames of a format or codec this build does not decode (a newer sender's): never decoded, played as a concealment. */
  [[nodiscard]] qint64 unknownCodecFrames() const noexcept { return m_unknownCodecFrames; }

private:
  void produceFramePeriod();

  JitterBuffer m_jitterBuffer;
  OpusFrameDecoder m_decoder;
  AudioProcessorInterface* mp_processor;
  int m_frameSamples; ///< The newest frame's duration, read at each period: what a conceal fills
  std::vector<float> m_decoded;
  size_t m_decodedRead = 0;
  size_t m_renderedUpTo = 0; ///< How much of m_decoded has passed the processor's render side: whole chunks, as each is handed out
  bool m_farEndMuted = false;
  bool m_farEndOnHold = false;
  AudioLevelMeter m_playbackLevel;
  qint64 m_malformedFrames = 0;
  qint64 m_unknownCodecFrames = 0;
};

#endif // MM_AUDIORECEIVEPIPELINE_H
