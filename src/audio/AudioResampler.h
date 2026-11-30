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

#ifndef MM_AUDIORESAMPLER_H
#define MM_AUDIORESAMPLER_H

#include <span>
#include <vector>

/**
 * @class AudioResampler
 * @brief Converts a mono float stream from one sample rate to another, chunk by chunk: a windowed-sinc polyphase filter at the ratio of two integers.
 *
 * 44100 to 48000 is the common case (160/147 after the greatest common
 * divisor); 16000 or 8000 from and to 48000 are whole ratios. The filter
 * has c_tapsPerPhase taps per phase and a Kaiser window; its cut-off sits
 * just below the lower of the two Nyquist frequencies, so what the slower
 * rate cannot hold is removed, not folded back as alias.
 *
 * **Deliberately our own, one small class**: libopus exports no resampler,
 * the echo canceller's is not public API, and a third library (SpeexDSP)
 * for this alone is not worth its weight. **Equal rates copy**: no filter,
 * no delay.
 *
 * Streaming: process() keeps the filter's history between calls, so
 * chunks of any length give exactly the samples one long call would. The
 * output lags the input by latencyInputFrames() input samples.
 */
class AudioResampler
{
public:
  /** @brief Taps of each polyphase branch: the filter's length in input samples. */
  static constexpr int c_tapsPerPhase = 64;

  /** @brief The Kaiser window's beta: about 80 dB of stop-band attenuation. */
  static constexpr double c_kaiserBeta = 8.0;

  /** @brief The cut-off as a fraction of the lower Nyquist frequency: the transition band sits below it. */
  static constexpr double c_cutoffFraction = 0.85;

  /**
   * @param input_rate The rate of the samples process() is given, in Hz.
   * @param output_rate The rate it produces, in Hz.
   */
  AudioResampler( int input_rate, int output_rate );

  [[nodiscard]] int inputRate() const noexcept { return m_inputRate; }
  [[nodiscard]] int outputRate() const noexcept { return m_outputRate; }

  /** @brief True when the two rates are equal and process() only copies. */
  [[nodiscard]] bool isPassThrough() const noexcept { return m_upFactor == m_downFactor; }

  /** @brief The output's lag behind the input, in input samples: half the filter. */
  [[nodiscard]] double latencyInputFrames() const noexcept;

  /** @brief Resamples input, appending the samples it produces to output. */
  void process( std::span<const float> input, std::vector<float>& output );

  /** @brief Forgets the history, as a new stream. */
  void reset();

private:
  void designFilter();

  int m_inputRate;
  int m_outputRate;
  int m_upFactor = 1;
  int m_downFactor = 1;
  std::vector<float> m_coefficients;
  std::vector<float> m_buffer;
  long long m_position = 0;
};

#endif // MM_AUDIORESAMPLER_H
