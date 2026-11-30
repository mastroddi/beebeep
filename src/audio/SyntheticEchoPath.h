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

#ifndef MM_SYNTHETICECHOPATH_H
#define MM_SYNTHETICECHOPATH_H

#include <QtGlobal>

#include <array>
#include <mutex>
#include <random>
#include <span>
#include <vector>

/**
 * @class SyntheticEchoPath
 * @brief A room without headphones for the synthetic devices: what the speaker plays comes back into the microphone, with a hum and noise.
 *
 * The synthetic speaker tells it every sample it plays, by the time it
 * plays (played()); the synthetic microphone adds to every sample it
 * captures (addTo()) the sample played delayMsecs before, at gainDb, plus
 * a 50 Hz mains hum with its harmonics at 100, 150 and 250 Hz (the
 * fundamental at humDbfs, the harmonics 6, 10 and 14 dB below it) and
 * white noise at noiseDbfs. A sample never played reads as silence.
 *
 * **Both sides on one clock**: times are the monotonic clock's
 * milliseconds, the same the synthetic devices pace on, turned into one
 * 48 kHz sample index -- so the echo's delay is exactly the one asked,
 * whatever batches the speaker is pulled in.
 *
 * Thread-safe (one mutex): the two devices may live on different threads.
 */
class SyntheticEchoPath
{
public:
  /** @brief How much of what was played is kept for the echo: the longest delay plus a margin. */
  static constexpr int c_historyMsecs = 2000;
  /** @brief A level at or below this is off (no hum, no noise). */
  static constexpr int c_offDbfs = -120;

  SyntheticEchoPath( int delay_msecs, int gain_db, int hum_dbfs, int noise_dbfs );

  /** @brief samples were played from start_msecs on, one each 1/48 ms. */
  void played( double start_msecs, std::span<const float> samples );

  /** @brief Adds the echo, the hum and the noise to samples captured from start_msecs on. */
  void addTo( double start_msecs, std::span<float> samples );

  [[nodiscard]] int delayMsecs() const noexcept { return m_delayMsecs; }

private:
  [[nodiscard]] static qint64 sampleIndex( double msecs ) noexcept;

  const int m_delayMsecs;
  const float m_gain;
  const float m_humAmplitude;
  const float m_noiseAmplitude;
  std::array<float, 4> m_humGains{};  ///< Each harmonic's amplitude: the fundamental's, then 6, 10 and 14 dB below it
  std::mutex m_mutex;
  std::vector<float> m_history;      ///< What was played, by sample index modulo its size
  std::vector<qint64> m_historyAt;   ///< The sample index each slot holds; another one reads as silence
  std::minstd_rand m_random{ 1975 };
};

#endif // MM_SYNTHETICECHOPATH_H
