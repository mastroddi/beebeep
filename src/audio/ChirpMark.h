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

#ifndef MM_CHIRPMARK_H
#define MM_CHIRPMARK_H

#include <vector>

/**
 * @class ChirpMark
 * @brief The mark a synthetic source emits and a synthetic sink listens for: a 30 ms linear chirp from 500 to 3500 Hz.
 *
 * **A chirp, not a tone or a click**: it sweeps the band a voice codec
 * keeps, so it survives Opus at low bit rates and noise suppression treats
 * it as speech-like energy; and its autocorrelation has one sharp peak, so
 * its arrival is found to a fraction of a millisecond. Short raised-cosine
 * fades at both ends keep it from clicking.
 */
class ChirpMark
{
public:
  static constexpr int c_durationMsecs = 30;
  static constexpr double c_startHz = 500.0;
  static constexpr double c_endHz = 3500.0;
  static constexpr double c_fadeMsecs = 3.0;

  /** @brief The mark's samples at 48 kHz, its peak amplitude amplitude (linear, full scale 1). */
  [[nodiscard]] static std::vector<float> samples( float amplitude );

  /** @brief The mark's length in samples at 48 kHz. */
  [[nodiscard]] static int frameCount() noexcept;
};

#endif // MM_CHIRPMARK_H
