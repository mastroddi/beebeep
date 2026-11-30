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

#ifndef MM_AUDIOLEVELMETER_H
#define MM_AUDIOLEVELMETER_H

#include <span>

/**
 * @class AudioLevelMeter
 * @brief How loud a stream of samples is: each block's RMS and peak in dBFS, and a smoothed 0-1 level a meter can draw.
 *
 * The smoothed level rises at once with a louder block and falls by
 * c_releaseDbPerBlock per block, the way a meter's needle does, mapped from
 * c_floorDbfs (0) to 0 dBFS (1).
 */
class AudioLevelMeter
{
public:
  /** @brief The quietest level drawn above zero, and what silence reads in dBFS. */
  static constexpr float c_floorDbfs = -60.0f;

  /** @brief How fast the smoothed level falls, per block measured. */
  static constexpr float c_releaseDbPerBlock = 3.0f;

  /** @brief Measures one block and moves the smoothed level. */
  void addSamples( std::span<const float> samples ) noexcept;

  /** @brief The last block's RMS, in dBFS (c_floorDbfs or above). */
  [[nodiscard]] float rmsDbfs() const noexcept { return m_rmsDbfs; }

  /** @brief The last block's peak, in dBFS (c_floorDbfs or above). */
  [[nodiscard]] float peakDbfs() const noexcept { return m_peakDbfs; }

  /** @brief The last block's RMS, linear. */
  [[nodiscard]] float rms() const noexcept { return m_rms; }

  /** @brief The smoothed level, 0 (silence) to 1 (full scale). */
  [[nodiscard]] float level() const noexcept;

  /** @brief Back to silence. */
  void reset() noexcept;

  /** @brief The RMS of a block, linear; 0 for an empty block. */
  [[nodiscard]] static float rmsOf( std::span<const float> samples ) noexcept;

  /** @brief The largest absolute sample of a block. */
  [[nodiscard]] static float peakOf( std::span<const float> samples ) noexcept;

  /** @brief A linear amplitude in dBFS, never below c_floorDbfs. */
  [[nodiscard]] static float toDbfs( float amplitude ) noexcept;

private:
  float m_rms = 0.0f;
  float m_rmsDbfs = c_floorDbfs;
  float m_peakDbfs = c_floorDbfs;
  float m_smoothedDbfs = c_floorDbfs;
};

#endif // MM_AUDIOLEVELMETER_H
